// 版权与工程归属：HeroKill
// 职责：核销 HK-CORE-006 Step 28C-05（05.01～05.15）受控多层嵌套、栈顶推进、唯一请求、状态隔离、选序/取消保持与主/追加效果挂起恢复。
// 依赖：AutomationTest、HKControlledNestingKernel.h。
// 生命周期边界：仅 WITH_DEV_AUTOMATION_TESTS 下运行，零修改既有 174 项旧测试与 HeroKillBattle.h。

#include "CoreMinimal.h"
#include "Kernel/HKControlledNestingKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28C05ATests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FHKAtomicStartConfig MakeBaseConfig(int32 SeatCount = 4, int32 MaxBudget = 256)
	{
		FHKAtomicStartConfig Cfg;
		Cfg.BattleId = 501ULL;
		Cfg.BattleSeed = 12345ULL;
		Cfg.TurnOwnerSeat = 0;
		Cfg.MaxRootBudget = MaxBudget;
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
		return Cfg;
	}

	FHKAtomicSourceBehavior MakeTestListener(
		int32 Seat,
		const FString& SkillId,
		int32 ListenTestKind,
		bool bMandatory,
		int32 Priority = 5,
		bool bAskConfirm = false,
		bool bRequiresPayment = false)
	{
		FHKAtomicSourceBehavior Beh;
		Beh.Registration.OwnerSeat = Seat;
		Beh.Registration.SkillId = SkillId;
		Beh.Registration.HandlerId = TEXT("EFF_TEST_PUBLISH_FACT");
		Beh.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact;
		Beh.Registration.ControlledTestKind = ListenTestKind;
		Beh.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Beh.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Beh.Registration.bMandatory = bMandatory;
		Beh.Registration.Priority = Priority;
		Beh.bAskConfirm = bAskConfirm;
		Beh.bRequiresPayment = bRequiresPayment;
		return Beh;
	}

	FHKAtomicEffectStep MakePublishStep(int32 TestKind, int32 IntTag = 0, bool bAskBefore = false)
	{
		FHKAtomicEffectStep Step;
		Step.HandlerId = TEXT("EFF_TEST_PUBLISH_FACT");
		Step.PublishTestKind = TestKind;
		Step.IntTag = IntTag;
		Step.bAskChoiceBeforeFinish = bAskBefore;
		return Step;
	}

	FHKAtomicEffectStep MakeNoopStep(bool bAskBefore = false, bool bExemptB289 = false)
	{
		FHKAtomicEffectStep Step;
		Step.HandlerId = TEXT("EFF_NOOP");
		Step.bAskChoiceBeforeFinish = bAskBefore;
		Step.bExemptSourceDeathB289 = bExemptB289;
		return Step;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_01Test, "HeroKill.S28C05.05_01.GrandchildExitsBeforeSecondActionAndSibling", HeroKillS28C05ATests::Flags)
bool FHeroKillS28C05_01Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05ATests::MakeBaseConfig(4);
	// A(Kind=1) 有两监听：L1（2动作：动作0发孙事件Kind=2，动作1普通执行）与 L2（同级项）
	FHKAtomicSourceBehavior L1 = HeroKillS28C05ATests::MakeTestListener(0, TEXT("L1"), 1, true, 9);
	L1.MainEffects.Add(HeroKillS28C05ATests::MakePublishStep(2));
	L1.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	FHKAtomicSourceBehavior L2 = HeroKillS28C05ATests::MakeTestListener(1, TEXT("L2"), 1, true, 5);
	L2.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	FHKAtomicSourceBehavior Grand = HeroKillS28C05ATests::MakeTestListener(2, TEXT("GRAND"), 2, true, 5);
	Grand.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	Cfg.SourceBehaviors = { L1, L2, Grand };

	FHKAtomicKernel Kernel;
	FString Err;
	TestTrue(TEXT("开局成功"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
	FHKFactParticipants Parts; Parts.ActorSeat = 0; Parts.TurnOwnerSeat = 0;
	TestTrue(TEXT("提交根事实 Kind=1"), Kernel.TestOnly_SubmitControlledRootFact(1, 0, Parts, Err));

	// 验证轨迹顺序：L1:Main:0 -> GRAND:Main:0 -> L1:Main:1 -> L2:Main:0
	TArray<FString> ExecOrder;
	for (const FHKTraceEntry& T : Kernel.GetTraceLog())
	{
		if (T.Tag == TEXT("EFF_EXEC")) ExecOrder.Add(T.Detail);
	}
	TestEqual(TEXT("共执行 4 个效果段"), ExecOrder.Num(), 4);
	if (ExecOrder.Num() == 4)
	{
		TestEqual(TEXT("第1段 L1:Main:0"), ExecOrder[0], TEXT("L1:Main:0"));
		TestEqual(TEXT("第2段 孙树 GRAND:Main:0 先退"), ExecOrder[1], TEXT("GRAND:Main:0"));
		TestEqual(TEXT("第3段 L1:Main:1"), ExecOrder[2], TEXT("L1:Main:1"));
		TestEqual(TEXT("第4段 同级项 L2:Main:0"), ExecOrder[3], TEXT("L2:Main:0"));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_02Test, "HeroKill.S28C05.05_02.FiveAndTenLevelNestingWithTwoSuspends", HeroKillS28C05ATests::Flags)
bool FHeroKillS28C05_02Test::RunTest(const FString& Parameters)
{
	auto RunDepth = [this](int32 Depth) -> bool
	{
		FHKAtomicStartConfig Cfg = HeroKillS28C05ATests::MakeBaseConfig(4);
		for (int32 d = 1; d <= Depth; ++d)
		{
			const bool bPause = (d == 2 || d == Depth);
			FHKAtomicSourceBehavior Beh = HeroKillS28C05ATests::MakeTestListener(d % 4, FString::Printf(TEXT("D%d"), d), d, !bPause, 5, bPause);
			if (d < Depth)
			{
				Beh.MainEffects.Add(HeroKillS28C05ATests::MakePublishStep(d + 1));
			}
			else
			{
				Beh.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
			}
			Cfg.SourceBehaviors.Add(Beh);
		}
		FHKAtomicKernel Kernel; FString Err;
		if (!Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err)) return false;
		FHKFactParticipants Parts; Parts.ActorSeat = 0;
		if (!Kernel.TestOnly_SubmitControlledRootFact(1, 0, Parts, Err)) return false;

		int32 Waits = 0;
		while (Kernel.GetOpenRequest().bOpen)
		{
			++Waits;
			const FHKDecisionRequest& Req = Kernel.GetOpenRequest();
			FHKAtomicDecisionSubmission Sub;
			Sub.BattleId = Req.BattleId; Sub.RequestSeq = Req.RequestSeq;
			Sub.ResponderSeat = Req.ResponderSeat; Sub.Kind = Req.Kind; Sub.bAccept = true;
			if (!Kernel.SubmitDecision(Sub, Err)) return false;
		}
		TestEqual(FString::Printf(TEXT("%d 层嵌套精确挂起 2 次"), Depth), Waits, 2);
		TestEqual(FString::Printf(TEXT("%d 层嵌套结束栈清零"), Depth), Kernel.GetFrameStackDepth(), 0);
		return true;
	};
	TestTrue(TEXT("5 层嵌套通过"), RunDepth(5));
	TestTrue(TEXT("10 层嵌套通过"), RunDepth(10));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_03Test, "HeroKill.S28C05.05_03.OnlyTopOfStackOpenRequestAnswerable", HeroKillS28C05ATests::Flags)
bool FHeroKillS28C05_03Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05ATests::MakeBaseConfig(4);
	FHKAtomicSourceBehavior Parent = HeroKillS28C05ATests::MakeTestListener(0, TEXT("PARENT"), 1, false, 5, true);
	Parent.MainEffects.Add(HeroKillS28C05ATests::MakePublishStep(2));
	FHKAtomicSourceBehavior Child = HeroKillS28C05ATests::MakeTestListener(1, TEXT("CHILD"), 2, false, 5, true);
	Child.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	Cfg.SourceBehaviors = { Parent, Child };

	FHKAtomicKernel Kernel; FString Err;
	Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	FHKFactParticipants Parts; Parts.ActorSeat = 0;
	Kernel.TestOnly_SubmitControlledRootFact(1, 0, Parts, Err);

	const FHKDecisionRequest ParentReq = Kernel.GetOpenRequest();
	TestEqual(TEXT("父先挂起于席 0"), ParentReq.ResponderSeat, 0);
	FHKAtomicDecisionSubmission SubP{ ParentReq.BattleId, ParentReq.RequestSeq, ParentReq.ResponderSeat, ParentReq.Kind, EHKAtomicFrameKind::None, true };
	TestTrue(TEXT("答复父确认"), Kernel.SubmitDecision(SubP, Err));

	const FHKDecisionRequest ChildReq = Kernel.GetOpenRequest();
	TestEqual(TEXT("子挂起于席 1"), ChildReq.ResponderSeat, 1);
	TestFalse(TEXT("子激活期父旧请求禁止抢答"), Kernel.SubmitDecision(SubP, Err));
	TestEqual(TEXT("子请求仍保持开放"), Kernel.GetOpenRequest().RequestSeq, ChildReq.RequestSeq);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_04Test, "HeroKill.S28C05.05_04.RejectWrongIdentityAndTokenKeepOpenRequest", HeroKillS28C05ATests::Flags)
bool FHeroKillS28C05_04Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05ATests::MakeBaseConfig(4);
	FHKAtomicSourceBehavior Beh = HeroKillS28C05ATests::MakeTestListener(0, TEXT("OPT"), 1, false, 5, true);
	Beh.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	Cfg.SourceBehaviors = { Beh };

	FHKAtomicKernel Kernel; FString Err;
	Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	FHKFactParticipants Parts; Parts.ActorSeat = 0;
	Kernel.TestOnly_SubmitControlledRootFact(1, 0, Parts, Err);

	const FHKDecisionRequest Req = Kernel.GetOpenRequest();
	FHKAtomicDecisionSubmission Bad;
	Bad.BattleId = Req.BattleId + 1; Bad.RequestSeq = Req.RequestSeq; Bad.ResponderSeat = Req.ResponderSeat; Bad.Kind = Req.Kind; Bad.bAccept = true;
	TestFalse(TEXT("错局号拒绝"), Kernel.SubmitDecision(Bad, Err));

	Bad.BattleId = Req.BattleId; Bad.ResponderSeat = 3;
	TestFalse(TEXT("错席位拒绝"), Kernel.SubmitDecision(Bad, Err));

	Bad.ResponderSeat = Req.ResponderSeat; Bad.Kind = EHKRequestKind::DyingRescue;
	TestFalse(TEXT("错请求种类拒绝"), Kernel.SubmitDecision(Bad, Err));

	Bad.Kind = Req.Kind; Bad.RequestSeq = Req.RequestSeq + 99;
	TestFalse(TEXT("错序号拒绝"), Kernel.SubmitDecision(Bad, Err));

	Bad.RequestSeq = Req.RequestSeq; Bad.ChosenToken = 999999ULL;
	TestFalse(TEXT("错令牌拒绝"), Kernel.SubmitDecision(Bad, Err));

	TestTrue(TEXT("原开放请求原样保留"), Kernel.GetOpenRequest().bOpen && Kernel.GetOpenRequest().RequestSeq == Req.RequestSeq);
	TestEqual(TEXT("拒绝期间效果执行 0 次"), Kernel.GetEffectExecCount(TEXT("OPT:Main:0")), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_05Test, "HeroKill.S28C05.05_05.PreCommitRetryableVsPostCommitNoReplay", HeroKillS28C05ATests::Flags)
bool FHeroKillS28C05_05Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05ATests::MakeBaseConfig(4);
	FHKAtomicSourceBehavior Beh = HeroKillS28C05ATests::MakeTestListener(0, TEXT("OPT"), 1, false, 5, true);
	Beh.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	Cfg.SourceBehaviors = { Beh };

	FHKAtomicKernel Kernel; FString Err;
	Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	FHKFactParticipants Parts; Parts.ActorSeat = 0;
	TestTrue(TEXT("合法根提交进入等待"), Kernel.TestOnly_SubmitControlledRootFact(1, 0, Parts, Err));
	TestFalse(TEXT("等待期间禁止重发根事实"), Kernel.TestOnly_SubmitControlledRootFact(1, 0, Parts, Err));

	const FHKDecisionRequest Req = Kernel.GetOpenRequest();
	FHKAtomicDecisionSubmission Bad{ Req.BattleId, Req.RequestSeq, 2, Req.Kind, EHKAtomicFrameKind::None, true };
	TestFalse(TEXT("提交前错席失败可重试"), Kernel.SubmitDecision(Bad, Err));
	FHKAtomicDecisionSubmission Good{ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::None, true };
	TestTrue(TEXT("重试合法应答成功"), Kernel.SubmitDecision(Good, Err));
	TestEqual(TEXT("效果恰执行一次"), Kernel.GetEffectExecCount(TEXT("OPT:Main:0")), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_06Test, "HeroKill.S28C05.05_06.DuplicateChildResultDeliveryRejected", HeroKillS28C05ATests::Flags)
bool FHeroKillS28C05_06Test::RunTest(const FString& Parameters)
{
	// 父技能段 0 发射子事实(Kind=2)压入子窗，子窗返回消费后，父帧停于段 1 技能内确认并驻留栈顶（M2-R1-05）
	FHKAtomicStartConfig Cfg = HeroKillS28C05ATests::MakeBaseConfig(4);
	FHKAtomicSourceBehavior ParentBeh = HeroKillS28C05ATests::MakeTestListener(0, TEXT("PARENT_LIVE"), 1, true);
	ParentBeh.MainEffects.Add(HeroKillS28C05ATests::MakePublishStep(2));
	ParentBeh.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep(true));
	FHKAtomicSourceBehavior ChildBeh = HeroKillS28C05ATests::MakeTestListener(1, TEXT("CHILD_ONCE"), 2, true);
	ChildBeh.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	Cfg.SourceBehaviors = { ParentBeh, ChildBeh };

	FHKAtomicKernel Kernel; FString Err;
	TestTrue(TEXT("开局成功"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
	FHKFactParticipants Parts; Parts.ActorSeat = 0; Parts.TurnOwnerSeat = 0;
	TestTrue(TEXT("提交根事实并停于活父帧第二段确认"), Kernel.TestOnly_SubmitControlledRootFact(1, 0, Parts, Err));

	// 校验当前处于非空栈且活父帧驻留栈顶，且子结果已合法交付消费
	TestEqual(TEXT("当前帧栈非空（根窗 + 活父帧共 2 层）"), Kernel.GetFrameStackDepth(), 2);
	TestTrue(TEXT("活父帧挂起开放请求"), Kernel.GetOpenRequest().bOpen);
	TestEqual(TEXT("开放请求来自栈顶 SkillTrigger 父帧"), Kernel.GetOpenRequestFrameKind(), EHKAtomicFrameKind::SkillTrigger);
	const uint64 LiveParentId = Kernel.GetLastDeliveredParentEventId();
	const uint64 ConsumedChildId = Kernel.GetLastDeliveredChildEventId();
	TestTrue(TEXT("已记录有效父子交付事件号"), LiveParentId != 0ULL && ConsumedChildId != 0ULL);
	TestEqual(TEXT("开放请求源事件号即为活父帧事件号"), Kernel.GetOpenRequest().SourceEventId, LiveParentId);
	TestEqual(TEXT("父段 0 已执行 1 次"), Kernel.GetEffectExecCount(TEXT("PARENT_LIVE:Main:0")), 1);
	TestEqual(TEXT("子技能已执行 1 次"), Kernel.GetEffectExecCount(TEXT("CHILD_ONCE:Main:0")), 1);
	TestEqual(TEXT("父段 1 尚未执行"), Kernel.GetEffectExecCount(TEXT("PARENT_LIVE:Main:1")), 0);

	// 1. 活父帧在栈：重复交付已消费子事件号必须被门禁拒绝且诊断非空
	FString DupErr;
	TestFalse(TEXT("活父帧在栈重复交付已消费子号必须拒绝"),
		Kernel.TryDeliverChildResult(LiveParentId, ConsumedChildId, DupErr));
	TestTrue(TEXT("重复交付返回明确非空诊断"), !DupErr.IsEmpty() && (DupErr.Contains(TEXT("已消费")) || DupErr.Contains(TEXT("重复交付"))));

	// 2. 活父帧在栈：错父事件号（含不存在号与非栈顶根帧号）交付必须被拒绝且诊断非空
	FString BadParentErr;
	TestFalse(TEXT("活父帧在栈错父号 999999 交付必须拒绝"),
		Kernel.TryDeliverChildResult(999999ULL, ConsumedChildId, BadParentErr));
	TestTrue(TEXT("错父号返回明确非空诊断"), !BadParentErr.IsEmpty() && BadParentErr.Contains(TEXT("不匹配")));

	FString NonTopParentErr;
	TestFalse(TEXT("活父帧在栈向非栈顶根父帧交付必须拒绝"),
		Kernel.TryDeliverChildResult(1ULL, ConsumedChildId, NonTopParentErr));
	TestTrue(TEXT("非栈顶父号返回明确非空诊断"), !NonTopParentErr.IsEmpty() && NonTopParentErr.Contains(TEXT("不匹配")));

	// 3. 门禁拒绝后内核不故障、挂起请求保留，合法恢复父帧恰执行 1 次、不重复推进
	TestEqual(TEXT("门禁拒绝后对局仍为进行中"), Kernel.GetOutcome(), EHKBattleOutcome::InProgress);
	TestEqual(TEXT("门禁拒绝后栈深保持 2"), Kernel.GetFrameStackDepth(), 2);
	const FHKDecisionRequest Req = Kernel.GetOpenRequest();
	TestTrue(TEXT("恢复挂起父帧段 1"), Kernel.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::SkillTrigger, true }, Err));
	TestEqual(TEXT("恢复完成后帧栈清零"), Kernel.GetFrameStackDepth(), 0);
	TestEqual(TEXT("父段 0 仍恰执行 1 次"), Kernel.GetEffectExecCount(TEXT("PARENT_LIVE:Main:0")), 1);
	TestEqual(TEXT("子技能仍恰执行 1 次"), Kernel.GetEffectExecCount(TEXT("CHILD_ONCE:Main:0")), 1);
	TestEqual(TEXT("父段 1 恰执行 1 次无重复推进"), Kernel.GetEffectExecCount(TEXT("PARENT_LIVE:Main:1")), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_07Test, "HeroKill.S28C05.05_07.AdjacentFactsReenterSameSource", HeroKillS28C05ATests::Flags)
bool FHeroKillS28C05_07Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05ATests::MakeBaseConfig(4);
	FHKAtomicSourceBehavior Beh = HeroKillS28C05ATests::MakeTestListener(0, TEXT("REENTER"), 1, true);
	Beh.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	Cfg.SourceBehaviors = { Beh };

	FHKAtomicKernel Kernel; FString Err;
	Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	FHKFactParticipants Parts; Parts.ActorSeat = 0;
	TestTrue(TEXT("事实 1 触发"), Kernel.TestOnly_SubmitControlledRootFact(1, 10, Parts, Err));
	TestTrue(TEXT("相邻独立事实 2 允许同来源重进"), Kernel.TestOnly_SubmitControlledRootFact(1, 11, Parts, Err));
	TestEqual(TEXT("同一来源两次独立事实共执行 2 次"), Kernel.GetEffectExecCount(TEXT("REENTER:Main:0")), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_08Test, "HeroKill.S28C05.05_08.SourceDeathStopsFollowupAndTerminalZeroRequests", HeroKillS28C05ATests::Flags)
bool FHeroKillS28C05_08Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05ATests::MakeBaseConfig(4);
	FHKAtomicSourceBehavior Beh = HeroKillS28C05ATests::MakeTestListener(0, TEXT("TWO_STEP"), 1, true);
	Beh.MainEffects.Add(HeroKillS28C05ATests::MakePublishStep(2));
	Beh.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	FHKAtomicSourceBehavior Child = HeroKillS28C05ATests::MakeTestListener(1, TEXT("PAUSE"), 2, false, 5, true);
	Child.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	Cfg.SourceBehaviors = { Beh, Child };

	FHKAtomicKernel Kernel; FString Err;
	Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	FHKFactParticipants Parts; Parts.ActorSeat = 0;
	Kernel.TestOnly_SubmitControlledRootFact(1, 0, Parts, Err);
	Kernel.TestOnly_MarkSeatDeadNonTerminal(0);

	const FHKDecisionRequest Req = Kernel.GetOpenRequest();
	FHKAtomicDecisionSubmission Sub{ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::None, true };
	TestTrue(TEXT("答复子请求"), Kernel.SubmitDecision(Sub, Err));
	TestEqual(TEXT("来源 0 死亡后第二受限动作停止执行"), Kernel.GetEffectExecCount(TEXT("TWO_STEP:Main:1")), 0);

	// 终局注入后零开放请求
	Kernel.TestOnly_ForceTerminal(EHKBattleOutcome::EnemyWin, TEXT("HumanDead"));
	TestFalse(TEXT("终局后无任何开放玩法请求"), Kernel.GetOpenRequest().bOpen);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_09Test, "HeroKill.S28C05.05_09.BudgetExactFitVsMinusOneFaultsWithDiagnostic", HeroKillS28C05ATests::Flags)
bool FHeroKillS28C05_09Test::RunTest(const FString& Parameters)
{
	auto RunWithBudget = [](int32 MaxBudget, FHKAtomicKernel& OutKernel)
	{
		FHKAtomicStartConfig Cfg = HeroKillS28C05ATests::MakeBaseConfig(4, MaxBudget);
		FHKAtomicSourceBehavior B1 = HeroKillS28C05ATests::MakeTestListener(0, TEXT("B1"), 1, false, 5, true);
		B1.MainEffects.Add(HeroKillS28C05ATests::MakePublishStep(2));
		FHKAtomicSourceBehavior B2 = HeroKillS28C05ATests::MakeTestListener(1, TEXT("B2"), 2, true);
		B2.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
		Cfg.SourceBehaviors = { B1, B2 };
		FString Err;
		OutKernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
		FHKFactParticipants Parts; Parts.ActorSeat = 0;
		OutKernel.TestOnly_SubmitControlledRootFact(1, 0, Parts, Err);
		if (OutKernel.GetOpenRequest().bOpen)
		{
			const FHKDecisionRequest Req = OutKernel.GetOpenRequest();
			FHKAtomicDecisionSubmission Sub{ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::None, true };
			OutKernel.SubmitDecision(Sub, Err);
		}
	};

	// 根窗口(1) + B1技能帧(1) + 子窗口(1) + B2技能帧(1) = 精确需要 4 格预算
	FHKAtomicKernel ExactKernel;
	RunWithBudget(4, ExactKernel);
	TestEqual(TEXT("恰足 4 格预算正常完成"), ExactKernel.GetOutcome(), EHKBattleOutcome::InProgress);
	TestEqual(TEXT("B2 正常执行"), ExactKernel.GetEffectExecCount(TEXT("B2:Main:0")), 1);

	FHKAtomicKernel ShortKernel;
	RunWithBudget(3, ShortKernel);
	TestEqual(TEXT("缺一 3 格预算置 Faulted"), ShortKernel.GetOutcome(), EHKBattleOutcome::Faulted);
	TestEqual(TEXT("故障码为 BudgetExceeded"), ShortKernel.GetFaultInfo().Code, EHKFaultCode::BudgetExceeded);
	TestEqual(TEXT("缺一截断后 B2 未执行"), ShortKernel.GetEffectExecCount(TEXT("B2:Main:0")), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_10Test, "HeroKill.S28C05.05_10.CrossWaitLoopConsumesRootBudgetNoOverflow", HeroKillS28C05ATests::Flags)
bool FHeroKillS28C05_10Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05ATests::MakeBaseConfig(4, 16);
	FHKAtomicSourceBehavior Loop = HeroKillS28C05ATests::MakeTestListener(0, TEXT("LOOP"), 1, false, 5, true);
	Loop.MainEffects.Add(HeroKillS28C05ATests::MakePublishStep(1));
	Cfg.SourceBehaviors = { Loop };

	FHKAtomicKernel Kernel; FString Err;
	Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	FHKFactParticipants Parts; Parts.ActorSeat = 0;
	Kernel.TestOnly_SubmitControlledRootFact(1, 0, Parts, Err);

	int32 Responses = 0;
	while (Kernel.GetOpenRequest().bOpen && Responses < 32)
	{
		++Responses;
		const FHKDecisionRequest Req = Kernel.GetOpenRequest();
		FHKAtomicDecisionSubmission Sub{ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::None, true };
		Kernel.SubmitDecision(Sub, Err);
	}
	TestTrue(TEXT("跨多次应答持续推进"), Responses >= 3);
	TestEqual(TEXT("最终由根预算安全截断无栈溢出"), Kernel.GetFaultInfo().Code, EHKFaultCode::BudgetExceeded);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_11Test, "HeroKill.S28C05.05_11.StateOwnershipAuditAndParallelPhaseRejected", HeroKillS28C05ATests::Flags)
bool FHeroKillS28C05_11Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05ATests::MakeBaseConfig(4);
	FHKAtomicKernel Kernel; FString Err;
	Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	TestTrue(TEXT("压入 TurnPhase 帧并挂起"), Kernel.TestOnly_StartTypedRootFrame(EHKAtomicFrameKind::TurnPhase, 0, 1, 0, false, Err));
	TestFalse(TEXT("当前阶段未退出时并行换阶段必须拒绝"), Kernel.TestOnly_TryParallelPhaseAdvance(Err));
	TestEqual(TEXT("阶段帧原样保留"), Kernel.GetFrameStackDepth(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_12Test, "HeroKill.S28C05.05_12.ParentOrderPreservedAcrossChildQueueInit", HeroKillS28C05ATests::Flags)
bool FHeroKillS28C05_12Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05ATests::MakeBaseConfig(4);
	// 父窗口席 0 有两同级可选 OA/OB；OA 执行时触发子窗口 Kind=2，子返回后父剩余项 OB 不应重弹 SkillOrderChoice
	FHKAtomicSourceBehavior OA = HeroKillS28C05ATests::MakeTestListener(0, TEXT("OA"), 1, false, 5, false);
	OA.MainEffects.Add(HeroKillS28C05ATests::MakePublishStep(2));
	FHKAtomicSourceBehavior OB = HeroKillS28C05ATests::MakeTestListener(0, TEXT("OB"), 1, false, 5, false);
	OB.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	FHKAtomicSourceBehavior Child = HeroKillS28C05ATests::MakeTestListener(1, TEXT("C2"), 2, true, 5, false);
	Child.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	Cfg.SourceBehaviors = { OA, OB, Child };

	FHKAtomicKernel Kernel; FString Err;
	Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	FHKFactParticipants Parts; Parts.ActorSeat = 0;
	Kernel.TestOnly_SubmitControlledRootFact(1, 0, Parts, Err);

	const FHKDecisionRequest Req = Kernel.GetOpenRequest();
	TestEqual(TEXT("弹出一次 SkillOrderChoice"), Req.Kind, EHKRequestKind::SkillOrderChoice);
	FHKAtomicDecisionSubmission Sub{ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::None, true };
	Sub.OrderedInstanceIds = { 1ULL, 2ULL };
	TestTrue(TEXT("提交父顺位 OA->OB"), Kernel.SubmitDecision(Sub, Err));
	TestFalse(TEXT("子返回后直接按父已定顺序执行完 OB，不重弹选序"), Kernel.GetOpenRequest().bOpen);
	TestEqual(TEXT("OB 完整执行 1 次"), Kernel.GetEffectExecCount(TEXT("OB:Main:0")), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_13Test, "HeroKill.S28C05.05_13.ParentCancelDoesNotLeakToChildAndRestoresOnReturn", HeroKillS28C05ATests::Flags)
bool FHeroKillS28C05_13Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05ATests::MakeBaseConfig(4);
	// 父窗口(Kind=1)：席 0 有强制(触发子窗口Kind=2) + 可选1(进支付后取消) + 可选2(被关闭)；子窗口(Kind=2)：席 0 可选仍可正常询问
	FHKAtomicSourceBehavior POpt1 = HeroKillS28C05ATests::MakeTestListener(0, TEXT("P_OPT1"), 1, false, 9, true, true);
	POpt1.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	FHKAtomicSourceBehavior POpt2 = HeroKillS28C05ATests::MakeTestListener(0, TEXT("P_OPT2"), 1, false, 5, true, false);
	POpt2.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	FHKAtomicSourceBehavior PSeat1 = HeroKillS28C05ATests::MakeTestListener(1, TEXT("P_SEAT1"), 1, true, 5, false);
	PSeat1.MainEffects.Add(HeroKillS28C05ATests::MakePublishStep(2));
	FHKAtomicSourceBehavior ChildOpt0 = HeroKillS28C05ATests::MakeTestListener(0, TEXT("CHILD_OPT0"), 2, false, 5, true);
	ChildOpt0.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	Cfg.SourceBehaviors = { POpt1, POpt2, PSeat1, ChildOpt0 };

	FHKAtomicKernel Kernel; FString Err;
	Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	FHKFactParticipants Parts; Parts.ActorSeat = 0;
	Kernel.TestOnly_SubmitControlledRootFact(1, 0, Parts, Err);

	// 1. 席 0 确认 P_OPT1 进入支付 -> 取消支付（关闭父机会 P_OPT2）
	FHKDecisionRequest Req = Kernel.GetOpenRequest();
	Kernel.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::None, true }, Err);
	Req = Kernel.GetOpenRequest();
	TestEqual(TEXT("进入支付阶段"), Req.Kind, EHKRequestKind::SkillPayment);
	Kernel.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::None, false, true }, Err);

	// 2. 席 1 触发子窗口 Kind=2，子窗口中席 0 仍可正常询问并确认
	Req = Kernel.GetOpenRequest();
	TestTrue(TEXT("子窗口席 0 仍正常询问"), Req.bOpen && Req.ResponderSeat == 0 && Req.PromptKey == TEXT("CHILD_OPT0"));
	Kernel.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::None, true }, Err);
	TestEqual(TEXT("子窗口席 0 正常执行"), Kernel.GetEffectExecCount(TEXT("CHILD_OPT0:Main:0")), 1);
	TestEqual(TEXT("父窗口席 0 剩余可选 P_OPT2 仍保持关闭"), Kernel.GetEffectExecCount(TEXT("P_OPT2:Main:0")), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_14Test, "HeroKill.S28C05.05_14.FirstMainEffectYieldsAndResumesSecondOnce", HeroKillS28C05ATests::Flags)
bool FHeroKillS28C05_14Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05ATests::MakeBaseConfig(4);
	FHKAtomicSourceBehavior Parent = HeroKillS28C05ATests::MakeTestListener(0, TEXT("TWO_MAIN"), 1, true);
	Parent.MainEffects.Add(HeroKillS28C05ATests::MakePublishStep(2));
	Parent.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	FHKAtomicSourceBehavior Child = HeroKillS28C05ATests::MakeTestListener(1, TEXT("CHILD2"), 2, false, 5, true);
	Child.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	Cfg.SourceBehaviors = { Parent, Child };

	FHKAtomicKernel Kernel; FString Err;
	Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	FHKFactParticipants Parts; Parts.ActorSeat = 0;
	Kernel.TestOnly_SubmitControlledRootFact(1, 0, Parts, Err);

	// 挂起期间：第一主效果已提交 1 次，第二主效果必须为 0 次
	TestEqual(TEXT("挂起时第一主效果已执行 1 次"), Kernel.GetEffectExecCount(TEXT("TWO_MAIN:Main:0")), 1);
	TestEqual(TEXT("挂起时第二主效果严禁提前执行"), Kernel.GetEffectExecCount(TEXT("TWO_MAIN:Main:1")), 0);

	const FHKDecisionRequest Req = Kernel.GetOpenRequest();
	Kernel.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::None, true }, Err);
	TestEqual(TEXT("恢复后第一主效果不重付仍为 1 次"), Kernel.GetEffectExecCount(TEXT("TWO_MAIN:Main:0")), 1);
	TestEqual(TEXT("恢复后第二主效果恰执行 1 次"), Kernel.GetEffectExecCount(TEXT("TWO_MAIN:Main:1")), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_15Test, "HeroKill.S28C05.05_15.LastMainAndFirstAppendedSuspendAndResumeInOrder", HeroKillS28C05ATests::Flags)
bool FHeroKillS28C05_15Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05ATests::MakeBaseConfig(4);
	FHKAtomicSourceBehavior Host = HeroKillS28C05ATests::MakeTestListener(0, TEXT("HOST"), 1, true);
	Host.MainEffects.Add(HeroKillS28C05ATests::MakePublishStep(2));
	Host.AppendedEffects.Add(HeroKillS28C05ATests::MakePublishStep(3));
	Host.AppendedEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	FHKAtomicSourceBehavior C2 = HeroKillS28C05ATests::MakeTestListener(1, TEXT("C2"), 2, false, 5, true);
	C2.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	FHKAtomicSourceBehavior C3 = HeroKillS28C05ATests::MakeTestListener(2, TEXT("C3"), 3, false, 5, true);
	C3.MainEffects.Add(HeroKillS28C05ATests::MakeNoopStep());
	Cfg.SourceBehaviors = { Host, C2, C3 };

	FHKAtomicKernel Kernel; FString Err;
	Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	FHKFactParticipants Parts; Parts.ActorSeat = 0;
	Kernel.TestOnly_SubmitControlledRootFact(1, 0, Parts, Err);

	TestEqual(TEXT("主末项挂起时追加项尚未执行"), Kernel.GetEffectExecCount(TEXT("HOST:App:0")), 0);
	FHKDecisionRequest Req = Kernel.GetOpenRequest();
	Kernel.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::None, true }, Err);

	TestEqual(TEXT("主末项子树退后首个追加项挂起"), Kernel.GetEffectExecCount(TEXT("HOST:App:0")), 1);
	TestEqual(TEXT("第二追加项尚未提前执行"), Kernel.GetEffectExecCount(TEXT("HOST:App:1")), 0);
	Req = Kernel.GetOpenRequest();
	Kernel.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::None, true }, Err);

	TestEqual(TEXT("第二追加项最终恰执行 1 次不丢失"), Kernel.GetEffectExecCount(TEXT("HOST:App:1")), 1);
	return true;
}

#endif
