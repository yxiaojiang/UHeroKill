// 版权与工程归属：HeroKill
// 职责：实现 HK-CORE-007 M1 最小骨架试点 KP-01～KP-04 自动化验收用例（B437 命中承接回血与对照、先问后掷与拒绝采样重抽、整批原子空手与权限边界、席位优先与取消范围对照）。
// 依赖：HeroKillKernelPilotTestHelper.h 与 UE AutomationTest 框架。
// 生命周期边界：仅在 Editor 测试模块编译，不修改既有 174 项测试。

#include "HeroKillKernelPilotTestHelper.h"

using namespace HeroKillKernelPilotTestInternal;

// ============================================================================
// KP-01：B437 龙鳞刀三区连环嵌套（真实命中承接回血 + 失掷对照 + 移除第三方 + 1 牌补 0）
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillKernelPilotKP01Test,
	"HeroKill.KernelPilot.KP01.B437NestedAndControls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillKernelPilotKP01Test::RunTest(const FString& Parameters)
{
	// 1) 主链：使用确定性命中种子（SampleU=2687 < 5000），真实落盘 首弃 -> 补 2 -> 承接实体 1 -> 席 2 回血 3->4 -> 重查三区再弃第 2 张
	{
		FHKCombatKernel Kernel;
		FString Err;
		const FHKStartConfig Cfg = MakeB437Config(PilotHitSeed, true, true, 12);
		TestTrue(TEXT("KP01 主链受限开局应成功"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));

		FHKActionRequest Atk{ Cfg.BattleId, EHKActionKind::AttackHit, 1, 4, 1, {} };
		TestTrue(TEXT("KP01 提交攻击命中应成功"), Kernel.SubmitAction(Atk, Err));

		TestEqual(TEXT("应询问命中前置替代"), Kernel.GetOpenRequest().Kind, EHKRequestKind::BeforeReplaceConfirm);
		FHKDecisionSubmission ConfirmB437{ Cfg.BattleId, Kernel.GetOpenRequest().RequestSeq, 1, EHKRequestKind::BeforeReplaceConfirm, true, false, 0ULL };
		TestTrue(TEXT("确认 B437 应成功"), Kernel.SubmitDecision(ConfirmB437, Err));

		const uint64 FirstDiscardSeq = Kernel.GetOpenRequest().RequestSeq;
		TestEqual(TEXT("首弃候选应为 3 张（1 手 + 1 装 + 1 判）"), Kernel.GetOpenRequest().Options.Num(), 3);
		FHKDecisionSubmission Discard1{ Cfg.BattleId, FirstDiscardSeq, 1, EHKRequestKind::SelectTargetCard, true, false, Kernel.GetOpenRequest().Options[0].OpaqueToken };
		TestTrue(TEXT("首弃提交应成功"), Kernel.SubmitDecision(Discard1, Err));

		// 强运已先补 2，此时栈顶挂起第三方席 2 的可选回复询问，首弃弃牌实体 1 尚在弃牌堆
		TestEqual(TEXT("强运补 2 后目标实时手牌应为 2"), Kernel.GetZones().GetHandCards(4).Num(), 2);
		TestTrue(TEXT("承接前首弃牌 1 应在弃牌堆"), Kernel.GetZones().GetDiscardPile().Contains(1));
		TestEqual(TEXT("承接前第三方席 2 体力应为 3"), Kernel.FindPlayer(2)->CurrentHp, 3);
		TestEqual(TEXT("应挂起第三方可选回复询问"), Kernel.GetOpenRequest().Kind, EHKRequestKind::SkillConfirm);
		TestEqual(TEXT("应由第三方席 2 应答"), Kernel.GetOpenRequest().ResponderSeat, 2);

		FHKDecisionSubmission ConfirmThird{ Cfg.BattleId, Kernel.GetOpenRequest().RequestSeq, 2, EHKRequestKind::SkillConfirm, true, false, 0ULL };
		TestTrue(TEXT("第三方确认承接回血应成功"), Kernel.SubmitDecision(ConfirmThird, Err));

		// 第三方概率真实命中：必须在进入第二弃前完整结清 承接实体 1 到席 2 手牌 + 席 2 体力 3->4 + 其后置窗
		TestTrue(TEXT("第三方应真实承接首弃实体牌 1 至手牌"), Kernel.GetZones().GetHandCards(2).Contains(1));
		TestFalse(TEXT("承接后实体牌 1 不再在弃牌堆"), Kernel.GetZones().GetDiscardPile().Contains(1));
		TestEqual(TEXT("第三方概率命中后体力应由 3 回复至 4"), Kernel.FindPlayer(2)->CurrentHp, 4);
		TestEqual(TEXT("自然判定统计应记录 1 次尝试 1 次命中"), Kernel.GetNaturalRollStats().Successes, 1);

		// 第三方子树完全结清后，父连续弃牌才恢复并重查实时三区（2 新手牌 + 1 装 + 1 判 = 4 项）
		TestEqual(TEXT("应弹出第二弃选牌请求"), Kernel.GetOpenRequest().Kind, EHKRequestKind::SelectTargetCard);
		TestTrue(TEXT("第二弃序号必须大于首弃序号"), Kernel.GetOpenRequest().RequestSeq > FirstDiscardSeq);
		TestEqual(TEXT("第二弃实时三区候选应为 4 张"), Kernel.GetOpenRequest().Options.Num(), 4);

		FHKDecisionSubmission Discard2{ Cfg.BattleId, Kernel.GetOpenRequest().RequestSeq, 1, EHKRequestKind::SelectTargetCard, true, false, Kernel.GetOpenRequest().Options[0].OpaqueToken };
		TestTrue(TEXT("第二弃提交应成功"), Kernel.SubmitDecision(Discard2, Err));

		// 第二弃子树未结清前父攻击不得退出
		TestTrue(TEXT("第二弃子树挂起时栈深应 > 1"), Kernel.GetFrameStackDepth() > 1);
		TestEqual(TEXT("第二弃触发第三方询问"), Kernel.GetOpenRequest().Kind, EHKRequestKind::SkillConfirm);
		FHKDecisionSubmission DeclineSecondThird{ Cfg.BattleId, Kernel.GetOpenRequest().RequestSeq, 2, EHKRequestKind::SkillConfirm, false, false, 0ULL };
		TestTrue(TEXT("第二弃第三方放弃应成功"), Kernel.SubmitDecision(DeclineSecondThird, Err));

		TestFalse(TEXT("全部结清后无开放请求"), Kernel.GetOpenRequest().bOpen);
		TestEqual(TEXT("全部结清后栈应为空"), Kernel.GetFrameStackDepth(), 0);
		TestEqual(TEXT("全部结清后上下文池槽归零"), Kernel.GetActiveContextCount(), 0);
		TestEqual(TEXT("B437 锁防伤后目标体力应维持 3（伤害为 0）"), Kernel.FindPlayer(4)->CurrentHp, 3);
		TestTrue(TEXT("牌区全量守恒必须成立"), Kernel.GetZones().VerifyConservation(Err));
		TestTrue(TEXT("规范轨迹根父子因果树必须闭合"), VerifyCanonicalTraceTreeClosure(Kernel, Err));

		// 验证因果顺序：InheritAndHealStarted & HealCommitted 在第二弃 AskDiscard 之前，且 AttackStrikeDone 在最末
		int32 IdxInherit = INDEX_NONE;
		int32 IdxHeal = INDEX_NONE;
		int32 IdxSecondAsk = INDEX_NONE;
		int32 IdxStrikeDone = INDEX_NONE;
		const TArray<FHKTraceEntry>& Trace = Kernel.GetCanonicalTrace();
		for (int32 i = 0; i < Trace.Num(); ++i)
		{
			if (Trace[i].Tag == TEXT("InheritAndHealStarted") && IdxInherit == INDEX_NONE) { IdxInherit = i; }
			if (Trace[i].Tag == TEXT("HealCommitted") && IdxHeal == INDEX_NONE) { IdxHeal = i; }
			if (Trace[i].Tag == TEXT("AskDiscard") && Trace[i].Detail == TEXT("Discard_2")) { IdxSecondAsk = i; }
			if (Trace[i].Tag == TEXT("AttackStrikeDone")) { IdxStrikeDone = i; }
		}
		TestTrue(TEXT("承接开始与回血提交均须在第二弃询问前结清"), IdxInherit != INDEX_NONE && IdxHeal != INDEX_NONE && IdxSecondAsk != INDEX_NONE && IdxInherit < IdxHeal && IdxHeal < IdxSecondAsk);
		TestTrue(TEXT("父攻击必须在第二弃子树全部完成后结束"), IdxStrikeDone != INDEX_NONE && IdxStrikeDone == Trace.Num() - 1);
	}

	// 2) 对照一：失掷种子对照（SampleU=7808 >= 5000），确认后概率未命中，第三方不承接也不回血
	{
		FHKCombatKernel Kernel;
		FString Err;
		const FHKStartConfig Cfg = MakeB437Config(PilotMissSeed, true, true, 12);
		TestTrue(TEXT("失掷对照开局"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
		FHKActionRequest Atk{ Cfg.BattleId, EHKActionKind::AttackHit, 1, 4, 1, {} };
		TestTrue(TEXT("失掷对照攻击"), Kernel.SubmitAction(Atk, Err));

		TArray<FScriptStep> Script = {
			{ EHKRequestKind::BeforeReplaceConfirm, 1, true,  false, 0, TEXT("") },
			{ EHKRequestKind::SelectTargetCard,     1, true,  false, 0, TEXT("") },
			{ EHKRequestKind::SkillConfirm,         2, true,  false, 0, TEXT("") },
			{ EHKRequestKind::SelectTargetCard,     1, true,  false, 0, TEXT("") },
			{ EHKRequestKind::SkillConfirm,         2, false, false, 0, TEXT("") }
		};
		TestTrue(TEXT("失掷对照完整结清"), RunScriptToCompletion(Kernel, Script, Err));
		TestEqual(TEXT("失掷后第三方未承接任何手牌"), Kernel.GetZones().GetHandCards(2).Num(), 0);
		TestEqual(TEXT("失掷后第三方体力维持 3"), Kernel.FindPlayer(2)->CurrentHp, 3);
		TestEqual(TEXT("失掷自然统计：1 尝试 0 命中"), Kernel.GetNaturalRollStats().Attempts, 1);
		TestEqual(TEXT("失掷自然统计命中为 0"), Kernel.GetNaturalRollStats().Successes, 0);
	}

	// 3) 对照二：移除第三方订阅，后代自然消失且主链正常结清
	{
		FHKCombatKernel Kernel;
		FString Err;
		const FHKStartConfig Cfg = MakeB437Config(PilotHitSeed, false, true, 12);
		TestTrue(TEXT("对照二开局"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));

		FHKActionRequest Atk{ Cfg.BattleId, EHKActionKind::AttackHit, 1, 4, 1, {} };
		TestTrue(TEXT("对照二攻击提交"), Kernel.SubmitAction(Atk, Err));

		TArray<FScriptStep> Script = {
			{ EHKRequestKind::BeforeReplaceConfirm, 1, true, false, 0, TEXT("") },
			{ EHKRequestKind::SelectTargetCard,     1, true, false, 0, TEXT("") },
			{ EHKRequestKind::SelectTargetCard,     1, true, false, 0, TEXT("") }
		};
		TestTrue(TEXT("移除第三方后应直接进入第二弃并完整结清"), RunScriptToCompletion(Kernel, Script, Err));
		TestEqual(TEXT("对照二第三方应无手牌"), Kernel.GetZones().GetHandCards(2).Num(), 0);
		TestEqual(TEXT("对照二目标体力维持 3"), Kernel.FindPlayer(4)->CurrentHp, 3);
	}

	// 4) 对照三：目标仅 1 张手牌且摸牌堆空（补牌 0 张），第二弃因实时三区为空合法结束
	{
		FHKCombatKernel Kernel;
		FString Err;
		const FHKStartConfig Cfg = MakeB437Config(PilotHitSeed, false, false, 1);
		TestTrue(TEXT("对照三开局"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));

		FHKActionRequest Atk{ Cfg.BattleId, EHKActionKind::AttackHit, 1, 4, 1, {} };
		TestTrue(TEXT("对照三攻击提交"), Kernel.SubmitAction(Atk, Err));

		TArray<FScriptStep> Script = {
			{ EHKRequestKind::BeforeReplaceConfirm, 1, true, false, 0, TEXT("") },
			{ EHKRequestKind::SelectTargetCard,     1, true, false, 0, TEXT("") }
		};
		TestTrue(TEXT("仅 1 张且补牌失败时第二弃应合法结束"), RunScriptToCompletion(Kernel, Script, Err));
		TestEqual(TEXT("对照三终局状态仍在进行中"), Kernel.GetOutcome(), EHKBattleOutcome::InProgress);
	}

	return true;
}

// ============================================================================
// KP-02：可选技先询问后掷骰、真实拒绝采样重抽与重复提交零增量
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillKernelPilotKP02Test,
	"HeroKill.KernelPilot.KP02.AskBeforeRollAndRejectionSampling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillKernelPilotKP02Test::RunTest(const FString& Parameters)
{
	// 分支 A：放弃发动、错席提交、重复 Advance() 全部零三流消耗与零自然分母
	{
		FHKCombatKernel Kernel;
		FString Err;
		const FHKStartConfig Cfg = MakeB437Config(PilotRejectionRedrawSeed, true, false, 10);
		TestTrue(TEXT("KP02-A 开局"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));

		FHKActionRequest Atk{ Cfg.BattleId, EHKActionKind::AttackHit, 1, 4, 1, {} };
		TestTrue(TEXT("KP02-A 攻击"), Kernel.SubmitAction(Atk, Err));
		TArray<FScriptStep> ToThird = {
			{ EHKRequestKind::BeforeReplaceConfirm, 1, true, false, 0, TEXT("") },
			{ EHKRequestKind::SelectTargetCard,     1, true, false, 0, TEXT("") }
		};
		TestTrue(TEXT("推进至第三方询问"), RunScriptPartial(Kernel, ToThird, Err));

		const FString SnapBefore = CaptureFullKernelSnapshot(Kernel);
		for (int32 i = 0; i < 5; ++i)
		{
			TestEqual(TEXT("挂起期重复 Advance 返回 WaitingInput"), Kernel.Advance(), EHKStepOutcome::WaitingInput);
		}
		FHKDecisionSubmission BadSeat{ Cfg.BattleId, Kernel.GetOpenRequest().RequestSeq, 5, EHKRequestKind::SkillConfirm, true, false, 0ULL };
		TestFalse(TEXT("错席提交应拒绝"), Kernel.SubmitDecision(BadSeat, Err));
		TestEqual(TEXT("等待与错席拒绝后完整快照不变"), CaptureFullKernelSnapshot(Kernel), SnapBefore);
		TestEqual(TEXT("SkillStream 为 0"), Kernel.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), 0ULL);
		TestEqual(TEXT("ShuffleStream 为 0"), Kernel.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), 0ULL);
		TestEqual(TEXT("AiStream 为 0"), Kernel.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI), 0ULL);
		TestEqual(TEXT("自然判定次数为 0"), Kernel.GetNaturalRollStats().Attempts, 0);

		FHKDecisionSubmission Decline{ Cfg.BattleId, Kernel.GetOpenRequest().RequestSeq, 2, EHKRequestKind::SkillConfirm, false, false, 0ULL };
		TestTrue(TEXT("第三方放弃应成功"), Kernel.SubmitDecision(Decline, Err));
		TestEqual(TEXT("放弃后 SkillStream 仍为 0"), Kernel.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), 0ULL);
		TestEqual(TEXT("放弃后 ShuffleStream 仍为 0"), Kernel.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), 0ULL);
		TestEqual(TEXT("放弃后 AiStream 仍为 0"), Kernel.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI), 0ULL);
		TestEqual(TEXT("放弃后自然分母仍为 0"), Kernel.GetNaturalRollStats().Attempts, 0);
	}

	// 分支 B：真实触发无偏拒绝采样重抽（RawDraws == 2, Attempts == 1）+ 有效确认后重复提交零增量
	{
		FHeroKillBattleRng RefRng(PilotRejectionRedrawSeed);
		FHeroKillNaturalRollStats RefStats;
		FHeroKillPermyriadRequest RefReq;
		RefReq.Threshold = 5000;
		RefReq.SkillId = TEXT("REF");
		FHeroKillPermyriadResult RefRes;
		FString RefErr;
		TestTrue(TEXT("独立参照判定应成功"), FHeroKillPermyriad::TryRoll(RefRng, RefReq, RefStats, RefRes, RefErr));
		const uint64 ExpectedRawDraws = RefRng.GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		TestTrue(TEXT("独立参照必须真实发生拒绝采样重抽（RawDraws > 1）"), ExpectedRawDraws > 1ULL);

		FHKCombatKernel Kernel;
		FString Err;
		const FHKStartConfig Cfg = MakeB437Config(PilotRejectionRedrawSeed, true, false, 10);
		TestTrue(TEXT("KP02-B 开局"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
		FHKActionRequest Atk{ Cfg.BattleId, EHKActionKind::AttackHit, 1, 4, 1, {} };
		TestTrue(TEXT("KP02-B 攻击"), Kernel.SubmitAction(Atk, Err));
		TArray<FScriptStep> ToThird = {
			{ EHKRequestKind::BeforeReplaceConfirm, 1, true, false, 0, TEXT("") },
			{ EHKRequestKind::SelectTargetCard,     1, true, false, 0, TEXT("") }
		};
		TestTrue(TEXT("推进至第三方询问"), RunScriptPartial(Kernel, ToThird, Err));

		const FHKDecisionSubmission ConfirmThird{ Cfg.BattleId, Kernel.GetOpenRequest().RequestSeq, 2, EHKRequestKind::SkillConfirm, true, false, 0ULL };
		TestTrue(TEXT("首次确认第三方概率回复"), Kernel.SubmitDecision(ConfirmThird, Err));
		TestEqual(TEXT("逻辑自然判定次数恰为 1"), Kernel.GetNaturalRollStats().Attempts, 1);
		TestEqual(TEXT("原始 PCG32 抽数与无偏拒绝采样重抽严格一致（2）"), Kernel.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), ExpectedRawDraws);
		TestEqual(TEXT("洗牌流零串扰"), Kernel.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), 0ULL);
		TestEqual(TEXT("AI 流零串扰"), Kernel.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI), 0ULL);

		// 有效确认后重复提交同一应答：必须拒绝且全状态与三流零增量
		const FString SnapAfterConfirm = CaptureFullKernelSnapshot(Kernel);
		TestFalse(TEXT("有效确认后重复提交同一应答必须拒绝"), Kernel.SubmitDecision(ConfirmThird, Err));
		TestEqual(TEXT("重复提交被拒后完整状态快照零变化"), CaptureFullKernelSnapshot(Kernel), SnapAfterConfirm);
	}

	return true;
}

// ============================================================================
// KP-03：整批原子拒绝、弃牌归属权限门禁与单批空手
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillKernelPilotKP03Test,
	"HeroKill.KernelPilot.KP03.AtomicBatchAndSingleHandEmpty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillKernelPilotKP03Test::RunTest(const FString& Parameters)
{
	FHKCombatKernel Kernel;
	FString Err;
	FHKStartConfig Cfg;
	Cfg.BattleId = 7003ULL;
	Cfg.BattleSeed = 12345ULL;
	Cfg.TurnOwnerSeat = 0;
	Cfg.Deck = MakePilotDeck(10, false);
	Cfg.Seats = MakeSevenSeats();
	Cfg.InitialHandBySeat.Add(0, { 1, 2 });
	Cfg.InitialHandBySeat.Add(4, { 3 });

	FHKPilotSourceDef Qiangyun;
	Qiangyun.SourceKey = TEXT("PILOT_QIANGYUN_KP03");
	Qiangyun.HandlerId = TEXT("PILOT_TEST_DRAW2");
	Qiangyun.OwnerSeat = 0;
	Qiangyun.Moment = EHKTriggerMoment::HandEmpty;
	Qiangyun.EffectKind = EHKPilotEffectKind::DrawCards;
	Qiangyun.bOnlyWhenOwnerIsSubject = true;
	Qiangyun.bMandatory = true;
	Qiangyun.ParamValue = 2;
	Cfg.Sources.Add(Qiangyun);

	TestTrue(TEXT("KP03 开局"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));

	// 1) 越权弃他席暗牌必须零副作用拒绝（吸收独立探针反例）
	const FString SnapInit = CaptureFullKernelSnapshot(Kernel);
	FHKActionRequest CrossSeatDiscard{ Cfg.BattleId, EHKActionKind::BatchDiscard, 0, 0, 0, { 3 } };
	TestFalse(TEXT("普通整批弃牌不可越权弃置他席手牌"), Kernel.SubmitAction(CrossSeatDiscard, Err));
	TestEqual(TEXT("越权弃牌被拒后完整状态与预算零变化"), CaptureFullKernelSnapshot(Kernel), SnapInit);

	// 2) 重复实体 ID 批次：整批原子拒绝、零移牌、零事实、零预算扣减
	FHKActionRequest BadDiscard{ Cfg.BattleId, EHKActionKind::BatchDiscard, 0, 0, 0, { 1, 1 } };
	TestFalse(TEXT("重复实体 ID 弃牌应整批原子拒绝"), Kernel.SubmitAction(BadDiscard, Err));
	TestEqual(TEXT("重复批次被拒后完整状态零变化"), CaptureFullKernelSnapshot(Kernel), SnapInit);

	// 3) 合法整批弃空 2 张手牌：仅触发 1 次空手事实，强运仅补 1 次（2 张）
	FHKActionRequest GoodDiscard{ Cfg.BattleId, EHKActionKind::BatchDiscard, 0, 0, 0, { 1, 2 } };
	TestTrue(TEXT("合法整批弃空应成功"), Kernel.SubmitAction(GoodDiscard, Err));
	TestEqual(TEXT("强运应仅补 1 次即 2 张手牌"), Kernel.GetZones().GetHandCards(0).Num(), 2);
	int32 HandEmptyTraceCount = 0;
	for (const FHKTraceEntry& E : Kernel.GetCanonicalTrace())
	{
		if (E.Tag == TEXT("HandEmptyFact")) { ++HandEmptyTraceCount; }
	}
	TestEqual(TEXT("整批弃空 2 张仅发布 1 次 HandEmptyFact"), HandEmptyTraceCount, 1);
	TestTrue(TEXT("牌区守恒"), Kernel.GetZones().VerifyConservation(Err));
	TestTrue(TEXT("轨迹因果树闭合"), VerifyCanonicalTraceTreeClosure(Kernel, Err));
	return true;
}

// ============================================================================
// KP-04：席位优先、强制先于可选、同席自选、单项放弃 vs 支付取消范围及子机会隔离
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillKernelPilotKP04Test,
	"HeroKill.KernelPilot.KP04.SeatFirstOrderAndPayCancel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillKernelPilotKP04Test::RunTest(const FString& Parameters)
{
	auto BuildKP04Config = []() -> FHKStartConfig
	{
		FHKStartConfig Cfg;
		Cfg.BattleId = 7004ULL;
		Cfg.BattleSeed = 4444ULL;
		Cfg.TurnOwnerSeat = 6;
		Cfg.Deck = MakePilotDeck(8, false);
		Cfg.Seats = MakeSevenSeats(3, 4);
		Cfg.InitialHandBySeat.Add(0, { 1 });

		// 远席 5：高优先强制（会回血触发子机会 AfterRecover）+ 远席可选
		FHKPilotSourceDef Seat5High;
		Seat5High.SourceKey = TEXT("S5_HIGH_MAND");
		Seat5High.HandlerId = TEXT("PILOT_TEST_REC");
		Seat5High.OwnerSeat = 5;
		Seat5High.Moment = EHKTriggerMoment::CardsMoved;
		Seat5High.EffectKind = EHKPilotEffectKind::RecordOrHealSelf;
		Seat5High.bOnlyWhenOwnerIsSubject = false;
		Seat5High.bMandatory = true;
		Seat5High.Priority = 99;
		Seat5High.ParamValue = 1;

		FHKPilotSourceDef Seat5Opt = Seat5High;
		Seat5Opt.SourceKey = TEXT("S5_OPT");
		Seat5Opt.bMandatory = false;
		Seat5Opt.Priority = 10;
		Seat5Opt.ParamValue = 0;

		// 归属席 6：1 强制 + 2 同级可选 + 1 子机会可选（订阅 AfterRecover，验证父机会支付取消不波及子机会）
		FHKPilotSourceDef Seat6Mand = Seat5High;
		Seat6Mand.SourceKey = TEXT("S6_MAND");
		Seat6Mand.OwnerSeat = 6;
		Seat6Mand.Priority = 1;
		Seat6Mand.ParamValue = 0;

		FHKPilotSourceDef Seat6OptA = Seat6Mand;
		Seat6OptA.SourceKey = TEXT("S6_OPT_A_PAY");
		Seat6OptA.bMandatory = false;
		Seat6OptA.Priority = 10;
		Seat6OptA.bRequiresPayment = true;

		FHKPilotSourceDef Seat6OptB = Seat6OptA;
		Seat6OptB.SourceKey = TEXT("S6_OPT_B");
		Seat6OptB.bRequiresPayment = false;

		FHKPilotSourceDef Seat6ChildOpt = Seat6OptB;
		Seat6ChildOpt.SourceKey = TEXT("S6_CHILD_OPT");
		Seat6ChildOpt.Moment = EHKTriggerMoment::AfterRecover;

		Cfg.Sources = { Seat5Opt, Seat5High, Seat6OptB, Seat6OptA, Seat6Mand, Seat6ChildOpt };
		return Cfg;
	};

	// 对照 A：进入支付后取消 -> 仅关闭席 6 本机会剩余可选（S6_OPT_B 跳过），但 S5_HIGH_MAND、席 6 子机会 S6_CHILD_OPT、他席可选 S5_OPT 全部继续
	{
		FHKCombatKernel Kernel;
		FString Err;
		const FHKStartConfig Cfg = BuildKP04Config();
		TestTrue(TEXT("KP04-A 开局"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));

		FHKActionRequest Discard{ Cfg.BattleId, EHKActionKind::BatchDiscard, 0, 0, 0, { 1 } };
		TestTrue(TEXT("KP04-A 弃牌触发窗口"), Kernel.SubmitAction(Discard, Err));

		TestEqual(TEXT("应弹出同席同级自选顺序"), Kernel.GetOpenRequest().Kind, EHKRequestKind::SkillOrderChoice);
		TestEqual(TEXT("应由回合归属席 6 选序"), Kernel.GetOpenRequest().ResponderSeat, 6);

		TArray<FScriptStep> Script = {
			{ EHKRequestKind::SkillOrderChoice, 6, true,  false, 0, TEXT("S6_OPT_A_PAY") },
			{ EHKRequestKind::SkillConfirm,     6, true,  false, 0, TEXT("") },
			{ EHKRequestKind::SkillPayment,     6, false, true,  0, TEXT("") }, // 席 6 支付取消 -> S6_OPT_B 跳过 -> S5_HIGH_MAND 执行并生子机会
			{ EHKRequestKind::SkillConfirm,     6, true,  false, 0, TEXT("") }, // 子机会中席 6 可选 S6_CHILD_OPT 仍可询问并执行！
			{ EHKRequestKind::SkillConfirm,     5, true,  false, 0, TEXT("") }  // 他席可选 S5_OPT 仍可询问并执行！
		};
		TestTrue(TEXT("执行支付取消与子机会/他席继续脚本"), RunScriptToCompletion(Kernel, Script, Err));

		TArray<FString> ExecutedOrder;
		for (const FHKTraceEntry& E : Kernel.GetCanonicalTrace())
		{
			if (E.Tag == TEXT("EffectExecuted")) { ExecutedOrder.Add(E.Detail); }
		}
		TestEqual(TEXT("支付取消后应恰有 4 项执行（S6_OPT_B 被跳过）"), ExecutedOrder.Num(), 4);
		if (ExecutedOrder.Num() == 4)
		{
			TestEqual(TEXT("第 1 个必为归属席强制技 S6_MAND"), ExecutedOrder[0], TEXT("S6_MAND"));
			TestEqual(TEXT("第 2 个必为远席高优强制技 S5_HIGH_MAND"), ExecutedOrder[1], TEXT("S5_HIGH_MAND"));
			TestEqual(TEXT("第 3 个必为子机会中席 6 可选技 S6_CHILD_OPT"), ExecutedOrder[2], TEXT("S6_CHILD_OPT"));
			TestEqual(TEXT("第 4 个必为远席可选技 S5_OPT"), ExecutedOrder[3], TEXT("S5_OPT"));
		}
	}

	// 对照 B：单项确认前放弃（未进支付）-> 不关闭席 6 本机会剩余可选（S6_OPT_B 仍被询问并执行）
	{
		FHKCombatKernel Kernel;
		FString Err;
		const FHKStartConfig Cfg = BuildKP04Config();
		TestTrue(TEXT("KP04-B 开局"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));

		FHKActionRequest Discard{ Cfg.BattleId, EHKActionKind::BatchDiscard, 0, 0, 0, { 1 } };
		TestTrue(TEXT("KP04-B 弃牌"), Kernel.SubmitAction(Discard, Err));

		TArray<FScriptStep> Script = {
			{ EHKRequestKind::SkillOrderChoice, 6, true,  false, 0, TEXT("S6_OPT_A_PAY") },
			{ EHKRequestKind::SkillConfirm,     6, false, false, 0, TEXT("") }, // 仅单项放弃，未进入支付
			{ EHKRequestKind::SkillConfirm,     6, true,  false, 0, TEXT("") }, // S6_OPT_B 仍必须弹出并允许执行！
			{ EHKRequestKind::SkillConfirm,     6, true,  false, 0, TEXT("") }, // S6_CHILD_OPT
			{ EHKRequestKind::SkillConfirm,     5, true,  false, 0, TEXT("") }  // S5_OPT
		};
		TestTrue(TEXT("单项放弃后 S6_OPT_B 仍应继续执行"), RunScriptToCompletion(Kernel, Script, Err));

		bool bSawOptB = false;
		for (const FHKTraceEntry& E : Kernel.GetCanonicalTrace())
		{
			if (E.Tag == TEXT("EffectExecuted") && E.Detail == TEXT("S6_OPT_B")) { bSawOptB = true; }
		}
		TestTrue(TEXT("单项放弃不得关闭同席剩余可选技 S6_OPT_B"), bSawOptB);
	}

	return true;
}
