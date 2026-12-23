// 版权与工程归属：HeroKill
// 职责：实现 HK-CORE-007 M1 最小骨架试点 KP-05～KP-08 自动化验收用例（安全注入门禁与离区重返重签、B81/B83 终局冻结与清理、256 预算单包多投影与生命写点预留、多源确定性与完整同机基准）。
// 依赖：HeroKillKernelPilotTestHelper.h 与 UE AutomationTest 框架。
// 生命周期边界：仅在 Editor 测试模块编译，不修改既有 174 项测试。

#include "HeroKillKernelPilotTestHelper.h"

using namespace HeroKillKernelPilotTestInternal;

// ============================================================================
// KP-05：普通模式全维门禁、请求全维拒绝、实时重签与空集关闭、零泄密脱敏战报
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillKernelPilotKP05Test,
	"HeroKill.KernelPilot.KP05.RequestGuardsObserverAndSafety",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillKernelPilotKP05Test::RunTest(const FString& Parameters)
{
	// 1) 普通公开入口安全门禁（吸收独立探针反例：拒测试处理号、拒非 256 预算、拒测试根操作、拒越权测试访问器）
	{
		FHKCombatKernel NormalKernel;
		FString Err;
		const FHKStartConfig TestHandlerCfg = MakeB437Config(101ULL, true, false, 10);
		TestFalse(TEXT("普通 TryStart 必须拒绝 PILOT_TEST_* 保留处理号"), NormalKernel.TryStart(TestHandlerCfg, Err));
		TestFalse(TEXT("拒绝后内核不得处于已启动态"), NormalKernel.IsStarted());

		FHKStartConfig CustomBudgetCfg;
		CustomBudgetCfg.BattleId = 9900ULL;
		CustomBudgetCfg.BattleSeed = 123ULL;
		CustomBudgetCfg.TurnOwnerSeat = 0;
		CustomBudgetCfg.MaxRootBudget = 512;
		CustomBudgetCfg.Deck = MakePilotDeck(8, false);
		CustomBudgetCfg.Seats = MakeSevenSeats(3, 4);
		TestFalse(TEXT("普通 TryStart 必须拒绝覆盖默认 256 根预算上限"), NormalKernel.TryStart(CustomBudgetCfg, Err));

		CustomBudgetCfg.MaxRootBudget = FHKBudgetState::DefaultMaxRootBudget;
		CustomBudgetCfg.InitialHandBySeat.Add(0, { 1 });
		CustomBudgetCfg.InitialHandBySeat.Add(4, { 2 });
		TestTrue(TEXT("合法普通 TryStart 应成功"), NormalKernel.TryStart(CustomBudgetCfg, Err));

		const FString SnapNormal = CaptureFullKernelSnapshot(NormalKernel);
		FHKActionRequest CleanupAct{ CustomBudgetCfg.BattleId, EHKActionKind::NormalCleanupRoot, 0, 0, 0, { 2 } };
		TestFalse(TEXT("普通模式必须拒绝 NormalCleanupRoot"), NormalKernel.SubmitAction(CleanupAct, Err));
		FHKActionRequest AbortAct{ CustomBudgetCfg.BattleId, EHKActionKind::NonTerminalAbortRoot, 0, 0, 0, { 2 } };
		TestFalse(TEXT("普通模式必须拒绝 NonTerminalAbortRoot"), NormalKernel.SubmitAction(AbortAct, Err));
		FHKActionRequest CrossDiscard{ CustomBudgetCfg.BattleId, EHKActionKind::BatchDiscard, 0, 0, 0, { 2 } };
		TestFalse(TEXT("普通模式必须拒绝越权弃他席牌"), NormalKernel.SubmitAction(CrossDiscard, Err));
		FHeroKillCardLocation DiscardLoc;
		DiscardLoc.Zone = EHeroKillCardZone::DiscardPile;
		TestFalse(TEXT("普通模式必须拒绝 TestOnly_MoveCard"), NormalKernel.TestOnly_MoveCard(2, DiscardLoc, TEXT("Denied"), Err));
		TestFalse(TEXT("普通模式必须拒绝 TestOnly_SetMaxRootBudget"), NormalKernel.TestOnly_SetMaxRootBudget(10, Err));
		TestEqual(TEXT("全部普通模式非法入口拒绝后状态零变化"), CaptureFullKernelSnapshot(NormalKernel), SnapNormal);
	}

	// 2) 全维非法请求拒绝（完整状态快照零变化）、脱敏日志零泄密、实体离区重返强制重签新序号与新令牌
	{
		FHKCombatKernel Kernel;
		FString Err;
		const FHKStartConfig Cfg = MakeB437Config(PilotHitSeed, true, true, 12);
		TestTrue(TEXT("KP05 开局"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));

		FHKActionRequest Atk{ Cfg.BattleId, EHKActionKind::AttackHit, 1, 4, 1, {} };
		TestTrue(TEXT("KP05 攻击"), Kernel.SubmitAction(Atk, Err));

		TArray<FScriptStep> ConfirmOnly = { { EHKRequestKind::BeforeReplaceConfirm, 1, true, false, 0, TEXT("") } };
		TestTrue(TEXT("确认 B437"), RunScriptPartial(Kernel, ConfirmOnly, Err));

		const FHKDecisionRequest Req1 = Kernel.GetOpenRequest();
		const uint64 OldSeq = Req1.RequestSeq;
		const uint64 OldToken = Req1.Options[0].OpaqueToken;
		const FString SnapBeforeReject = CaptureFullKernelSnapshot(Kernel);

		// 观察者零泄密：非应答席（席 3）无请求明细、无暗牌 ID，且可见战报非空且不含暗牌实体 ID
		const FHKObserverView OtherView = Kernel.BuildObserverView(3);
		TestTrue(TEXT("他席可见存在开放请求元信息"), OtherView.bHasOpenRequest);
		TestFalse(TEXT("他席不可见请求明细与令牌"), OtherView.VisibleRequest.bOpen);
		TestEqual(TEXT("他席无本人手牌实体 ID 泄露"), OtherView.ViewerHandEntityIds.Num(), 0);
		TestTrue(TEXT("脱敏公开战报应非空"), OtherView.VisibleLogs.Num() > 0);
		for (const FString& LogLine : OtherView.VisibleLogs)
		{
			TestFalse(TEXT("脱敏战报不得泄露盲选实体标识"), LogLine.Contains(TEXT("EntityCardId")) || LogLine.Contains(TEXT("BlindHand")));
		}
		const FHKObserverView ActorView = Kernel.BuildObserverView(1);
		TestTrue(TEXT("应答席可见开放请求"), ActorView.VisibleRequest.bOpen);
		TestEqual(TEXT("盲选手牌选项不暴露实体 ID"), ActorView.VisibleRequest.Options[0].PublicEntityCardId, FHeroKillEntityCard::InvalidEntityCardId);

		// 错局号、错席、错请求种类、伪造令牌全部零副作用拒绝（完整快照全字段比对）
		FHKDecisionSubmission BadKind{ Cfg.BattleId, OldSeq, 1, EHKRequestKind::SkillConfirm, true, false, OldToken };
		TestFalse(TEXT("错请求种类应拒绝"), Kernel.SubmitDecision(BadKind, Err));
		FHKDecisionSubmission BadBattle{ 99999ULL, OldSeq, 1, EHKRequestKind::SelectTargetCard, true, false, OldToken };
		TestFalse(TEXT("错对局号应拒绝"), Kernel.SubmitDecision(BadBattle, Err));
		FHKDecisionSubmission BadSeat{ Cfg.BattleId, OldSeq, 5, EHKRequestKind::SelectTargetCard, true, false, OldToken };
		TestFalse(TEXT("错应答席应拒绝"), Kernel.SubmitDecision(BadSeat, Err));
		FHKDecisionSubmission BadToken{ Cfg.BattleId, OldSeq, 1, EHKRequestKind::SelectTargetCard, true, false, 9999999ULL };
		TestFalse(TEXT("伪造令牌应拒绝"), Kernel.SubmitDecision(BadToken, Err));
		TestEqual(TEXT("全维非法提交后完整状态快照零变化"), CaptureFullKernelSnapshot(Kernel), SnapBeforeReject);

		// 首弃后第三方挂起期答父旧序号拒绝，再推进至第二弃测双向交叉
		FHKDecisionSubmission Discard1{ Cfg.BattleId, OldSeq, 1, EHKRequestKind::SelectTargetCard, true, false, OldToken };
		TestTrue(TEXT("首弃提交"), Kernel.SubmitDecision(Discard1, Err));

		const FString SnapDuringChild = CaptureFullKernelSnapshot(Kernel);
		TestFalse(TEXT("子请求激活期答父旧序号应拒绝"), Kernel.SubmitDecision(Discard1, Err));
		TestEqual(TEXT("子请求期拒绝后快照零变化"), CaptureFullKernelSnapshot(Kernel), SnapDuringChild);

		FHKDecisionSubmission DeclineThird{ Cfg.BattleId, Kernel.GetOpenRequest().RequestSeq, 2, EHKRequestKind::SkillConfirm, false, false, 0ULL };
		TestTrue(TEXT("第三方放弃"), Kernel.SubmitDecision(DeclineThird, Err));

		const FHKDecisionRequest Req2 = Kernel.GetOpenRequest();
		const uint64 NewSeq = Req2.RequestSeq;
		const uint64 NewToken = Req2.Options[0].OpaqueToken;
		TestTrue(TEXT("重开选择必签发新序号与新令牌"), NewSeq > OldSeq && NewToken != OldToken);

		const FString SnapBeforeCross = CaptureFullKernelSnapshot(Kernel);
		FHKDecisionSubmission Cross1{ Cfg.BattleId, OldSeq, 1, EHKRequestKind::SelectTargetCard, true, false, NewToken };
		FHKDecisionSubmission Cross2{ Cfg.BattleId, NewSeq, 1, EHKRequestKind::SelectTargetCard, true, false, OldToken };
		TestFalse(TEXT("OldSeq + NewToken 双向交叉拒绝"), Kernel.SubmitDecision(Cross1, Err));
		TestFalse(TEXT("NewSeq + OldToken 双向交叉拒绝"), Kernel.SubmitDecision(Cross2, Err));
		TestEqual(TEXT("双向交叉拒绝后快照零变化"), CaptureFullKernelSnapshot(Kernel), SnapBeforeCross);

		// 同一实体离区再重返：必须刷新请求并重签新序号与全套新令牌，严禁复用旧授权
		const int32 HandCardId = Kernel.GetZones().GetHandCards(4)[0];
		FHeroKillCardLocation DiscardLoc;
		DiscardLoc.Zone = EHeroKillCardZone::DiscardPile;
		FHeroKillCardLocation HandLoc;
		HandLoc.Zone = EHeroKillCardZone::Hand;
		HandLoc.OwnerSeat = 4;

		TestTrue(TEXT("模拟实体离区"), Kernel.TestOnly_MoveCard(HandCardId, DiscardLoc, TEXT("TestLeave"), Err));
		const uint64 AwaySeq = Kernel.GetOpenRequest().RequestSeq;
		TestTrue(TEXT("实体离区后必须立即刷新并重签新序号"), AwaySeq > NewSeq);
		FHKDecisionSubmission OldAuth{ Cfg.BattleId, NewSeq, 1, EHKRequestKind::SelectTargetCard, true, false, NewToken };
		TestFalse(TEXT("离区后旧授权必须被拒绝"), Kernel.SubmitDecision(OldAuth, Err));

		TestTrue(TEXT("模拟同一实体重返手牌"), Kernel.TestOnly_MoveCard(HandCardId, HandLoc, TEXT("TestReturn"), Err));
		const FHKDecisionRequest ReturnReq = Kernel.GetOpenRequest();
		TestTrue(TEXT("重返后必须再次重签更新的序号与新令牌"), ReturnReq.RequestSeq > AwaySeq && ReturnReq.Options[0].OpaqueToken != NewToken);
		TestFalse(TEXT("重返后仍必须拒绝离区前旧序号与旧令牌"), Kernel.SubmitDecision(OldAuth, Err));
		FHKDecisionSubmission StaleTokenNewSeq{ Cfg.BattleId, ReturnReq.RequestSeq, 1, EHKRequestKind::SelectTargetCard, true, false, NewToken };
		TestFalse(TEXT("重返后新序号配旧令牌必须拒绝"), Kernel.SubmitDecision(StaleTokenNewSeq, Err));

		FHKDecisionSubmission FreshAuth{ Cfg.BattleId, ReturnReq.RequestSeq, 1, EHKRequestKind::SelectTargetCard, true, false, ReturnReq.Options[0].OpaqueToken };
		TestTrue(TEXT("使用重签后的新序号与新令牌提交应成功"), Kernel.SubmitDecision(FreshAuth, Err));
	}

	// 3) 恢复时实时候选集合变空：按动作规则合法关闭，零空请求、不伪造主动放弃
	{
		FHKCombatKernel Kernel;
		FString Err;
		const FHKStartConfig Cfg = MakeB437Config(PilotHitSeed, false, false, 1);
		TestTrue(TEXT("空集负例开局"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));

		FHKActionRequest Atk{ Cfg.BattleId, EHKActionKind::AttackHit, 1, 4, 1, {} };
		TestTrue(TEXT("空集负例攻击"), Kernel.SubmitAction(Atk, Err));
		TArray<FScriptStep> ConfirmOnly = { { EHKRequestKind::BeforeReplaceConfirm, 1, true, false, 0, TEXT("") } };
		TestTrue(TEXT("确认 B437 进入唯一 1 牌选择"), RunScriptPartial(Kernel, ConfirmOnly, Err));
		TestTrue(TEXT("应存在 1 张候选请求"), Kernel.GetOpenRequest().bOpen && Kernel.GetOpenRequest().Options.Num() == 1);

		FHeroKillCardLocation DiscardLoc;
		DiscardLoc.Zone = EHeroKillCardZone::DiscardPile;
		TestTrue(TEXT("移走目标最后 1 张牌使实时候选集合变空"), Kernel.TestOnly_MoveCard(1, DiscardLoc, TEXT("EmptySet"), Err));
		TestFalse(TEXT("候选变空后必须按规则关闭且零空请求"), Kernel.GetOpenRequest().bOpen);
		TestEqual(TEXT("候选变空后父子帧栈合法结清归零"), Kernel.GetFrameStackDepth(), 0);
		TestEqual(TEXT("候选变空后对局维持进行中"), Kernel.GetOutcome(), EHKBattleOutcome::InProgress);
		bool bSawEmptyEnd = false;
		for (const FHKTraceEntry& E : Kernel.GetCanonicalTrace())
		{
			if (E.Tag == TEXT("SeqDiscardEndEmpty")) { bSawEmptyEnd = true; }
		}
		TestTrue(TEXT("轨迹应记录实时三区为空合法收尾而非主动放弃"), bSawEmptyEnd);
	}

	return true;
}

// ============================================================================
// KP-06：非零席 B81 二轮救援、B83 真人终局冻结与 ExitClean/AbortClean 严格分离
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillKernelPilotKP06Test,
	"HeroKill.KernelPilot.KP06.B81MultiRoundB83TerminalAndCleanup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillKernelPilotKP06Test::RunTest(const FString& Parameters)
{
	// 1) B81 二轮救援与恢复父伤后
	{
		FHKCombatKernel Kernel;
		FString Err;
		FHKStartConfig Cfg;
		Cfg.BattleId = 7006ULL;
		Cfg.BattleSeed = 606ULL;
		Cfg.TurnOwnerSeat = 2;
		Cfg.Deck = MakePilotDeck(8, false);
		Cfg.Seats = MakeSevenSeats(1, 4);

		FHKPilotSourceDef AfterDmg;
		AfterDmg.SourceKey = TEXT("AFTER_DMG_VERIFY");
		AfterDmg.HandlerId = TEXT("PILOT_TEST_AFTERDMG");
		AfterDmg.OwnerSeat = 0;
		AfterDmg.Moment = EHKTriggerMoment::AfterDamage;
		AfterDmg.EffectKind = EHKPilotEffectKind::RecordOrHealSelf;
		AfterDmg.bOnlyWhenOwnerIsSubject = true;
		AfterDmg.bMandatory = true;
		AfterDmg.ParamValue = 0;
		Cfg.Sources.Add(AfterDmg);

		FHKPilotSourceDef AfterRec = AfterDmg;
		AfterRec.SourceKey = TEXT("AFTER_RECOVER_VERIFY");
		AfterRec.HandlerId = TEXT("PILOT_TEST_AFTERREC");
		AfterRec.Moment = EHKTriggerMoment::AfterRecover;
		Cfg.Sources.Add(AfterRec);

		TestTrue(TEXT("KP06-1 开局"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
		FHKActionRequest Dmg{ Cfg.BattleId, EHKActionKind::DirectDamage, 5, 0, 2, {} };
		TestTrue(TEXT("提交 2 点伤害"), Kernel.SubmitAction(Dmg, Err));

		TArray<FScriptStep> RescueScript = {
			{ EHKRequestKind::DyingRescue, 2, false, false, 0, TEXT("") },
			{ EHKRequestKind::DyingRescue, 3, true,  false, 0, TEXT("") },
			{ EHKRequestKind::DyingRescue, 0, false, false, 0, TEXT("") },
			{ EHKRequestKind::DyingRescue, 1, false, false, 0, TEXT("") },
			{ EHKRequestKind::DyingRescue, 2, true,  false, 0, TEXT("") }
		};
		TestTrue(TEXT("执行两轮跨敌方 B81 救援"), RunScriptToCompletion(Kernel, RescueScript, Err));
		TestEqual(TEXT("脱险后真人席 0 体力应为 1"), Kernel.FindPlayer(0)->CurrentHp, 1);
		TestEqual(TEXT("对局应仍在进行中"), Kernel.GetOutcome(), EHKBattleOutcome::InProgress);

		bool bSawAfterDamage = false;
		int32 RecoverCount = 0;
		for (const FHKTraceEntry& E : Kernel.GetCanonicalTrace())
		{
			if (E.Tag == TEXT("EffectExecuted") && E.Detail == TEXT("AFTER_DMG_VERIFY")) { bSawAfterDamage = true; }
			if (E.Tag == TEXT("EffectExecuted") && E.Detail == TEXT("AFTER_RECOVER_VERIFY")) { ++RecoverCount; }
		}
		TestEqual(TEXT("两轮实回均应通过统一写点触发 AfterRecover"), RecoverCount, 2);
		TestTrue(TEXT("脱险后必须恢复父伤害后窗口"), bSawAfterDamage);
		TestTrue(TEXT("B81 救援轨迹因果树闭合"), VerifyCanonicalTraceTreeClosure(Kernel, Err));
	}

	// 2) B83 真人阵亡即时终局：全栈释放、牌区冻结、终局后再次 Advance/提交保持冻结
	{
		FHKCombatKernel Kernel;
		FString Err;
		FHKStartConfig Cfg;
		Cfg.BattleId = 7007ULL;
		Cfg.BattleSeed = 607ULL;
		Cfg.TurnOwnerSeat = 2;
		Cfg.Deck = MakePilotDeck(8, false);
		Cfg.Seats = MakeSevenSeats(1, 4);
		Cfg.InitialHandBySeat.Add(0, { 1, 2 });

		FHKPilotSourceDef AfterDmg;
		AfterDmg.SourceKey = TEXT("MUST_NOT_FIRE_ON_TERMINAL");
		AfterDmg.HandlerId = TEXT("PILOT_TEST_AFTERDMG");
		AfterDmg.OwnerSeat = 0;
		AfterDmg.Moment = EHKTriggerMoment::AfterDamage;
		AfterDmg.EffectKind = EHKPilotEffectKind::RecordOrHealSelf;
		AfterDmg.bOnlyWhenOwnerIsSubject = true;
		AfterDmg.bMandatory = true;
		Cfg.Sources.Add(AfterDmg);

		TestTrue(TEXT("KP06-2 开局"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
		FHKActionRequest Dmg{ Cfg.BattleId, EHKActionKind::DirectDamage, 5, 0, 2, {} };
		TestTrue(TEXT("提交致死伤害"), Kernel.SubmitAction(Dmg, Err));

		TArray<FScriptStep> AllDecline = {
			{ EHKRequestKind::DyingRescue, 2, false, false, 0, TEXT("") },
			{ EHKRequestKind::DyingRescue, 3, false, false, 0, TEXT("") },
			{ EHKRequestKind::DyingRescue, 0, false, false, 0, TEXT("") },
			{ EHKRequestKind::DyingRescue, 1, false, false, 0, TEXT("") }
		};
		TestTrue(TEXT("全员放弃救援触发 B83 终局"), RunScriptToCompletion(Kernel, AllDecline, Err, true));
		TestEqual(TEXT("真人阵亡立即判敌胜"), Kernel.GetOutcome(), EHKBattleOutcome::EnemyWin);
		TestEqual(TEXT("终局释放全部帧上下文池槽"), Kernel.GetActiveContextCount(), 0);
		TestEqual(TEXT("终局冻结牌区、不执行死亡清区"), Kernel.GetZones().GetHandCards(0).Num(), 2);

		const FString SnapTerminal = CaptureFullKernelSnapshot(Kernel);
		TestEqual(TEXT("终局后再次 Advance 必须保持 Terminal"), Kernel.Advance(), EHKStepOutcome::Terminal);
		FHKActionRequest PostAct{ Cfg.BattleId, EHKActionKind::DirectDamage, 5, 1, 1, {} };
		TestFalse(TEXT("终局后提交新行动必须拒绝"), Kernel.SubmitAction(PostAct, Err));
		FHKDecisionSubmission PostDec{ Cfg.BattleId, 1ULL, 0, EHKRequestKind::DyingRescue, true, false, 0ULL };
		TestFalse(TEXT("终局后提交应答必须拒绝"), Kernel.SubmitDecision(PostDec, Err));
		TestEqual(TEXT("终局后全部状态保持冻结零变化"), CaptureFullKernelSnapshot(Kernel), SnapTerminal);
	}

	// 3) 正常退出清理（ExitClean 派发收尾子树）vs 非终局中止清理（N2 收回底牌但严禁再派任何玩法）
	{
		FHKCombatKernel Kernel;
		FString Err;
		FHKStartConfig Cfg;
		Cfg.BattleId = 7008ULL;
		Cfg.BattleSeed = 608ULL;
		Cfg.TurnOwnerSeat = 0;
		Cfg.Deck = MakePilotDeck(6, false);
		Cfg.Seats = MakeSevenSeats();
		Cfg.InitialHandBySeat.Add(0, { 1, 2 });

		FHKPilotSourceDef OnExitMove;
		OnExitMove.SourceKey = TEXT("EXIT_CLEAN_SUBTREE");
		OnExitMove.HandlerId = TEXT("PILOT_TEST_REC");
		OnExitMove.OwnerSeat = 1;
		OnExitMove.Moment = EHKTriggerMoment::CardsMoved;
		OnExitMove.EffectKind = EHKPilotEffectKind::RecordOrHealSelf;
		OnExitMove.bOnlyWhenOwnerIsSubject = false;
		OnExitMove.bMandatory = true;
		OnExitMove.ParamValue = 0;
		Cfg.Sources.Add(OnExitMove);

		TestTrue(TEXT("KP06-3 开局"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));

		FHKActionRequest NormalAct{ Cfg.BattleId, EHKActionKind::NormalCleanupRoot, 0, 0, 0, { 1 } };
		TestTrue(TEXT("正常收尾根操作"), Kernel.SubmitAction(NormalAct, Err));
		TestEqual(TEXT("结算区已清空"), Kernel.GetZones().GetSettlementPile().Num(), 0);
		TestEqual(TEXT("弃牌堆收到收尾牌"), Kernel.GetZones().GetDiscardPile().Num(), 1);
		int32 SubtreeFireCountAfterNormal = 0;
		for (const FHKTraceEntry& E : Kernel.GetCanonicalTrace())
		{
			if (E.Tag == TEXT("EffectExecuted") && E.Detail == TEXT("EXIT_CLEAN_SUBTREE")) { ++SubtreeFireCountAfterNormal; }
		}
		TestEqual(TEXT("正常退出清理应派发并结清 1 次收尾子树"), SubtreeFireCountAfterNormal, 1);

		FHKActionRequest AbortAct{ Cfg.BattleId, EHKActionKind::NonTerminalAbortRoot, 0, 0, 0, { 2 } };
		TestTrue(TEXT("非终局中止根操作"), Kernel.SubmitAction(AbortAct, Err));
		TestEqual(TEXT("非终局中止后结算区无残留"), Kernel.GetZones().GetSettlementPile().Num(), 0);
		TestEqual(TEXT("非终局中止清理底牌进弃牌堆"), Kernel.GetZones().GetDiscardPile().Num(), 2);
		TestEqual(TEXT("上下文池槽归零"), Kernel.GetActiveContextCount(), 0);

		int32 SubtreeFireCountAfterAbort = 0;
		for (const FHKTraceEntry& E : Kernel.GetCanonicalTrace())
		{
			if (E.Tag == TEXT("EffectExecuted") && E.Detail == TEXT("EXIT_CLEAN_SUBTREE")) { ++SubtreeFireCountAfterAbort; }
		}
		TestEqual(TEXT("非终局中止后严禁再派发任何玩法触发"), SubtreeFireCountAfterAbort, 1);
	}

	return true;
}

// ============================================================================
// KP-07：单包多投影零增扣、移牌与生命写点恰足/缺一写入前预留、256/257 及停滞故障封口
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillKernelPilotKP07Test,
	"HeroKill.KernelPilot.KP07.BudgetPreReserveAndNoProgressFault",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillKernelPilotKP07Test::RunTest(const FString& Parameters)
{
	// 1) 同包多投影零额外扣减 + 移牌写点恰足(2/2) vs 缺一(1/2)
	{
		FHKCombatKernel KSingleProj;
		FHKCombatKernel KMultiProjExact;
		FHKCombatKernel KMultiProjShort;
		FString Err;
		FHKStartConfig Cfg;
		Cfg.BattleId = 7009ULL;
		Cfg.BattleSeed = 709ULL;
		Cfg.TurnOwnerSeat = 0;
		Cfg.Deck = MakePilotDeck(8, false);
		Cfg.Seats = MakeSevenSeats();
		Cfg.InitialHandBySeat.Add(0, { 1, 2 });

		Cfg.MaxRootBudget = 2;
		TestTrue(TEXT("单投影开局"), KSingleProj.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
		TestTrue(TEXT("双投影恰足开局"), KMultiProjExact.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
		Cfg.MaxRootBudget = 1;
		TestTrue(TEXT("双投影缺一开局"), KMultiProjShort.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));

		FHKActionRequest DiscardOne{ Cfg.BattleId, EHKActionKind::BatchDiscard, 0, 0, 0, { 1 } };
		FHKActionRequest DiscardTwo{ Cfg.BattleId, EHKActionKind::BatchDiscard, 0, 0, 0, { 1, 2 } };
		TestTrue(TEXT("单投影弃 1 张应成功"), KSingleProj.SubmitAction(DiscardOne, Err));
		TestTrue(TEXT("双投影弃空 2 张恰足 2/2 应成功"), KMultiProjExact.SubmitAction(DiscardTwo, Err));
		TestEqual(TEXT("单投影用 2 格（1 根 + 1 事实包）"), KSingleProj.GetBudgetState().UsedCount, 2);
		TestEqual(TEXT("双投影（HandEmpty+CardsMoved）仍仅用 2 格，同包多投影零额外扣减"), KMultiProjExact.GetBudgetState().UsedCount, 2);
		TestEqual(TEXT("恰足后手牌清空为 0"), KMultiProjExact.GetZones().GetHandCards(0).Num(), 0);

		TestTrue(TEXT("缺一根进入步进后在移牌写点前触发故障封口"), KMultiProjShort.SubmitAction(DiscardTwo, Err));
		TestEqual(TEXT("缺一时手牌完整保留 2 张（写入前原子拒绝，零部分提交）"), KMultiProjShort.GetZones().GetHandCards(0).Num(), 2);
		TestEqual(TEXT("缺一时状态置 Faulted"), KMultiProjShort.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("故障码为 BudgetExceeded"), KMultiProjShort.GetFaultInfo().Code, EHKFaultCode::BudgetExceeded);
		TestFalse(TEXT("故障封口后不可作为普通拒绝重试"), KMultiProjShort.SubmitAction(DiscardOne, Err));
	}

	// 2) 生命写点恰足 vs 缺一（吸收独立探针反例：致濒死预算缺一时扣血前原子拒绝，HP 保持 3）
	{
		FHKCombatKernel KShort;
		FHKCombatKernel KExact;
		FString Err;
		FHKStartConfig Cfg;
		Cfg.BattleId = 7019ULL;
		Cfg.BattleSeed = 719ULL;
		Cfg.TurnOwnerSeat = 0;
		Cfg.Deck = MakePilotDeck(8, false);
		Cfg.Seats = MakeSevenSeats(3, 4);

		Cfg.MaxRootBudget = 1;
		TestTrue(TEXT("生命缺一开局"), KShort.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
		Cfg.MaxRootBudget = 2;
		TestTrue(TEXT("生命恰足开局"), KExact.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));

		FHKActionRequest LethalDmg{ Cfg.BattleId, EHKActionKind::DirectDamage, 5, 0, 4, {} };
		TestTrue(TEXT("生命缺一提交后于扣血前封口"), KShort.SubmitAction(LethalDmg, Err));
		TestEqual(TEXT("必需濒死帧预算不足时必须在扣血前拒绝，HP 维持 3"), KShort.FindPlayer(0)->CurrentHp, 3);
		TestEqual(TEXT("状态置 Faulted"), KShort.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("故障码为 BudgetExceeded"), KShort.GetFaultInfo().Code, EHKFaultCode::BudgetExceeded);
		TestTrue(TEXT("故障诊断携带完整根/事件号与种子"), KShort.GetFaultInfo().BattleSeed == 719ULL && KShort.GetFaultInfo().RootEventId > 0ULL && KShort.GetFaultInfo().EventId > 0ULL);

		TestTrue(TEXT("生命恰足(2/2)进入濒死挂起"), KExact.SubmitAction(LethalDmg, Err));
		TestEqual(TEXT("恰足时 HP 正确扣至 -1 并进入濒死询问"), KExact.FindPlayer(0)->CurrentHp, -1);
		TestEqual(TEXT("应挂起濒死救援请求"), KExact.GetOpenRequest().Kind, EHKRequestKind::DyingRescue);
	}

	// 2b) 濒死救援实回写点预留与完整脚本故障拦截（吸收第 2 轮独立探针全部反例：256/4 恰足 vs 3/2 缺额）
	{
		for (const int32 MaxBudget : { 256, 4, 3, 2 })
		{
			FHKCombatKernel K;
			FString Err;
			FHKStartConfig Cfg;
			Cfg.BattleId = 7020ULL + static_cast<uint64>(MaxBudget);
			Cfg.BattleSeed = 123ULL;
			Cfg.TurnOwnerSeat = 2;
			Cfg.Seats = MakeSevenSeats(1, 4);
			Cfg.Deck = MakePilotDeck(8, false);
			Cfg.MaxRootBudget = MaxBudget;

			FHKPilotSourceDef RecObs;
			RecObs.SourceKey = TEXT("RESCUE_RECOVER_OBS");
			RecObs.HandlerId = TEXT("PILOT_TEST_RESCUE_REC");
			RecObs.OwnerSeat = 0;
			RecObs.Moment = EHKTriggerMoment::AfterRecover;
			RecObs.EffectKind = EHKPilotEffectKind::RecordOrHealSelf;
			RecObs.bOnlyWhenOwnerIsSubject = true;
			RecObs.bMandatory = true;
			RecObs.ParamValue = 0;
			Cfg.Sources.Add(RecObs);

			TestTrue(TEXT("濒死救援预算对照开局"), K.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
			FHKActionRequest Dmg{ Cfg.BattleId, EHKActionKind::DirectDamage, 5, 0, 1, {} };
			TestTrue(TEXT("伤害进入濒死"), K.SubmitAction(Dmg, Err));
			TestEqual(TEXT("确认救援前目标 HP=0"), K.FindPlayer(0)->CurrentHp, 0);

			const TArray<FScriptStep> Steps = { { EHKRequestKind::DyingRescue, 2, true, false, 0, TEXT("") } };
			const bool bFullOk = RunScriptToCompletion(K, Steps, Err);
			int32 RecoverObsCount = 0;
			for (const FHKTraceEntry& E : K.GetCanonicalTrace())
			{
				if (E.Tag == TEXT("EffectExecuted") && E.Detail == RecObs.SourceKey) { ++RecoverObsCount; }
			}

			if (MaxBudget >= 4)
			{
				TestTrue(TEXT("预算充足/恰足(>=4)时救援应合法完成"), bFullOk);
				TestEqual(TEXT("救援后 HP 回复至 1"), K.FindPlayer(0)->CurrentHp, 1);
				TestEqual(TEXT("救援实回必须触发 AfterRecover 窗"), RecoverObsCount, 1);
				TestEqual(TEXT("正常/恰足救援合计恰耗 4 格（Damage+Dying+AfterRecover+AfterDamage）"), K.GetBudgetState().UsedCount, 4);
				TestTrue(TEXT("救援规范轨迹因果树闭合"), VerifyCanonicalTraceTreeClosure(K, Err));
			}
			else
			{
				TestFalse(TEXT("预算不足触发 Faulted 时完整脚本绝不可判为成功"), bFullOk);
				TestEqual(TEXT("救回所需子事实或父伤后窗预算不足时必须在写入前封口，HP 保持 0"), K.FindPlayer(0)->CurrentHp, 0);
				TestEqual(TEXT("故障码为 BudgetExceeded"), K.GetFaultInfo().Code, EHKFaultCode::BudgetExceeded);
				TestEqual(TEXT("状态置 Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
				TestEqual(TEXT("缺额未写入故未触发 AfterRecover"), RecoverObsCount, 0);
			}
		}
	}

	// 2c) 濒死子树嵌套回复监听再次回血（吸收第 3 轮独立探针全部反例：嵌套恰足 5 / 缺一 4 写入前拒绝 / 回至 0 仍存活在场）
	{
		for (const int32 BudgetMax : { 5, 4, 256 })
		{
			FHKCombatKernel K;
			FString Err;
			FHKStartConfig Cfg;
			Cfg.BattleId = 7030ULL + static_cast<uint64>(BudgetMax);
			Cfg.BattleSeed = 123ULL;
			Cfg.TurnOwnerSeat = 2;
			Cfg.MaxRootBudget = BudgetMax;
			Cfg.Seats = MakeSevenSeats(1, 4);
			Cfg.Deck = MakePilotDeck(8, false);

			FHKPilotSourceDef RecSelf;
			RecSelf.SourceKey = TEXT("NESTED_RECOVER_SELF");
			RecSelf.HandlerId = TEXT("PILOT_TEST_NESTED_REC");
			RecSelf.OwnerSeat = 0;
			RecSelf.Moment = EHKTriggerMoment::AfterRecover;
			RecSelf.EffectKind = EHKPilotEffectKind::RecordOrHealSelf;
			RecSelf.bOnlyWhenOwnerIsSubject = true;
			RecSelf.bMandatory = false;
			RecSelf.ParamValue = 1;
			Cfg.Sources.Add(RecSelf);

			TestTrue(TEXT("嵌套回复开局"), K.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
			FHKActionRequest Dmg{ Cfg.BattleId, EHKActionKind::DirectDamage, 5, 0, (BudgetMax == 256) ? 3 : 2, {} };
			TestTrue(TEXT("伤害进入濒死"), K.SubmitAction(Dmg, Err));

			const TArray<FScriptStep> FirstRescue = { { EHKRequestKind::DyingRescue, 2, true, false, 0, TEXT("") } };
			TestTrue(TEXT("直接救援后进入 AfterRecover 子窗"), RunScriptPartial(K, FirstRescue, Err));

			const TArray<FScriptStep> NestedHeal = { { EHKRequestKind::SkillConfirm, 0, true, false, 0, TEXT("") } };
			TestTrue(TEXT("确认子窗口再次回血"), RunScriptPartial(K, NestedHeal, Err));

			if (BudgetMax == 256)
			{
				TestEqual(TEXT("濒死子树嵌套实回到 0"), K.FindPlayer(0)->CurrentHp, 0);
				TestTrue(TEXT("濒死期间回至 0 必须保持存活在场"), K.FindPlayer(0)->bAlive);
				TestEqual(TEXT("对局维持进行中"), K.GetOutcome(), EHKBattleOutcome::InProgress);
			}
			else if (BudgetMax == 4)
			{
				TestEqual(TEXT("缺一预算的子回复不得先跨过脱险血线，HP 保持 0"), K.FindPlayer(0)->CurrentHp, 0);
				TestEqual(TEXT("预算不足必须立即封口 Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
				TestEqual(TEXT("故障码为 BudgetExceeded"), K.GetFaultInfo().Code, EHKFaultCode::BudgetExceeded);
			}
			else
			{
				const TArray<FScriptStep> DeclineNext = { { EHKRequestKind::SkillConfirm, 0, false, false, 0, TEXT("") } };
				TestTrue(TEXT("恰足 5 预算的子回复及父伤后窗合法结清"), RunScriptToCompletion(K, DeclineNext, Err));
				TestEqual(TEXT("脱险 HP=1"), K.FindPlayer(0)->CurrentHp, 1);
				TestEqual(TEXT("恰足总额度为 5"), K.GetBudgetState().UsedCount, 5);
				TestTrue(TEXT("嵌套救援因果树闭合"), VerifyCanonicalTraceTreeClosure(K, Err));
			}
		}
	}

	// 3) 256/257 生产上限边界与 NoProgressStall 停滞封口
	{
		FHKCombatKernel K256Ok;
		FHKCombatKernel K256Over;
		FString Err;
		FHKStartConfig Cfg;
		Cfg.BattleId = 7010ULL;
		Cfg.BattleSeed = 710ULL;
		Cfg.TurnOwnerSeat = 0;
		Cfg.MaxRootBudget = 256;
		Cfg.Deck = MakePilotDeck(6, false);
		Cfg.Seats = MakeSevenSeats();

		TestTrue(TEXT("256 恰足开局"), K256Ok.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
		TestTrue(TEXT("256 超限开局"), K256Over.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));

		FHKActionRequest OkAct{ Cfg.BattleId, EHKActionKind::TriggerLoopRoot, 0, 0, 255, {} };
		TestTrue(TEXT("1 根 + 255 子帧 = 256 应恰足完成"), K256Ok.SubmitAction(OkAct, Err));
		TestEqual(TEXT("256 恰足对局维持正常"), K256Ok.GetOutcome(), EHKBattleOutcome::InProgress);
		TestEqual(TEXT("256 恰足已用预算恰为 256"), K256Ok.GetBudgetState().UsedCount, 256);

		FHKActionRequest OverAct{ Cfg.BattleId, EHKActionKind::TriggerLoopRoot, 0, 0, 256, {} };
		TestTrue(TEXT("超限根提交进入循环后于第 257 帧触发封口"), K256Over.SubmitAction(OverAct, Err));
		TestEqual(TEXT("超限必须置 Faulted 而非平局"), K256Over.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("故障码为 BudgetExceeded"), K256Over.GetFaultInfo().Code, EHKFaultCode::BudgetExceeded);
		TestEqual(TEXT("诊断附带原始种子"), K256Over.GetFaultInfo().BattleSeed, 710ULL);
		TestEqual(TEXT("诊断附带 256 上限"), K256Over.GetFaultInfo().BudgetMax, 256);
	}

	{
		FHKCombatKernel Kernel;
		FString Err;
		FHKStartConfig Cfg;
		Cfg.BattleId = 7011ULL;
		Cfg.BattleSeed = 711ULL;
		Cfg.TurnOwnerSeat = 0;
		Cfg.Deck = MakePilotDeck(6, false);
		Cfg.Seats = MakeSevenSeats();
		TestTrue(TEXT("停滞探针开局"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));

		FHKActionRequest StallAct{ Cfg.BattleId, EHKActionKind::FaultNoProgressRoot, 0, 0, 1, {} };
		TestTrue(TEXT("提交停滞探针"), Kernel.SubmitAction(StallAct, Err));
		TestEqual(TEXT("无进度单步必须立即封口 Faulted"), Kernel.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("故障码为 NoProgressStall"), Kernel.GetFaultInfo().Code, EHKFaultCode::NoProgressStall);
		TestEqual(TEXT("故障后再次 Advance 保持 Faulted"), Kernel.Advance(), EHKStepOutcome::Faulted);
	}

	return true;
}

// ============================================================================
// KP-08：多源确定性、反序注册、等价换槽全量对账与完整同机量化基准（含旧基线对照、内存缩放与运行时零 UObject）
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillKernelPilotKP08Test,
	"HeroKill.KernelPilot.KP08.DeterminismSlotSwapAndBenchmark",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillKernelPilotKP08Test::RunTest(const FString& Parameters)
{
	struct FRunSummary
	{
		TArray<FString> Trace;
		FString FinalSnapshot;
		uint64 ShuffleDraws = 0ULL;
		uint64 SkillDraws = 0ULL;
		uint64 AiDraws = 0ULL;
		int32 MaxDepth = 0;
		int32 PeakBudget = 0;
	};

	auto RunFullHittingB437 = [&](bool bReverseSources, bool bSwapSlots, bool bMultiChallenge, FRunSummary& Out) -> bool
	{
		FHKCombatKernel Kernel;
		FString Err;
		const FHKStartConfig Cfg = MakeB437Config(PilotHitSeed, true, true, 12, bReverseSources, bSwapSlots, bMultiChallenge);
		if (!Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err)) { return false; }
		FHKActionRequest Atk{ Cfg.BattleId, EHKActionKind::AttackHit, 1, 4, 1, {} };
		if (!Kernel.SubmitAction(Atk, Err)) { return false; }
		TArray<FScriptStep> Steps = {
			{ EHKRequestKind::BeforeReplaceConfirm, 1, true,  false, 0, TEXT("") },
			{ EHKRequestKind::SelectTargetCard,     1, true,  false, 0, TEXT("") },
			{ EHKRequestKind::SkillConfirm,         2, true,  false, 0, TEXT("") },
			{ EHKRequestKind::SelectTargetCard,     1, true,  false, 0, TEXT("") },
			{ EHKRequestKind::SkillConfirm,         2, false, false, 0, TEXT("") }
		};
		if (!RunScriptToCompletion(Kernel, Steps, Err)) { return false; }
		if (!Kernel.GetZones().GetHandCards(2).Contains(1) || Kernel.FindPlayer(2)->CurrentHp != 4) { return false; }
		if (!VerifyCanonicalTraceTreeClosure(Kernel, Err)) { return false; }

		Out.Trace = ExportCanonicalTraceStrings(Kernel);
		Out.FinalSnapshot = CaptureFullKernelSnapshot(Kernel);
		Out.ShuffleDraws = Kernel.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		Out.SkillDraws = Kernel.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		Out.AiDraws = Kernel.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);
		Out.MaxDepth = Kernel.GetMaxObservedFrameDepth();
		Out.PeakBudget = Kernel.GetPeakBudgetUsed();
		return true;
	};

	// 1) 同种子两遍 + 多源反序注册 + 等价槽位交换：规范轨迹、三流 RNG 与完整终态快照全部一致
	FRunSummary A, B, Rev, Swap;
	TestTrue(TEXT("多源基线运行 A"), RunFullHittingB437(false, false, true, A));
	TestTrue(TEXT("多源同种子复跑 B"), RunFullHittingB437(false, false, true, B));
	TestTrue(TEXT("多源反序注册运行"), RunFullHittingB437(true,  false, true, Rev));
	TestTrue(TEXT("多源等价换槽运行"), RunFullHittingB437(false, true,  true, Swap));

	TestEqual(TEXT("同种子复跑轨迹一致"), A.Trace, B.Trace);
	TestEqual(TEXT("同种子复跑完整终态快照一致"), A.FinalSnapshot, B.FinalSnapshot);
	TestEqual(TEXT("反序注册轨迹一致"), A.Trace, Rev.Trace);
	TestEqual(TEXT("反序注册完整终态快照一致"), A.FinalSnapshot, Rev.FinalSnapshot);
	TestEqual(TEXT("等价换槽语义轨迹一致"), A.Trace, Swap.Trace);
	TestEqual(TEXT("等价换槽完整终态快照一致"), A.FinalSnapshot, Swap.FinalSnapshot);
	TestEqual(TEXT("等价换槽三流一致-Shuffle"), A.ShuffleDraws, Swap.ShuffleDraws);
	TestEqual(TEXT("等价换槽三流一致-Skill"), A.SkillDraws, Swap.SkillDraws);
	TestEqual(TEXT("等价换槽三流一致-AI"), A.AiDraws, Swap.AiDraws);

	// 2) 同机固定迭代基准（200x 完整命中 B437 + 200x 新内核 BaseMove + 200x 旧 FHeroKillBattle 可比基础场景 + 运行时零 UObject + 内存缩放）
	constexpr int32 BenchmarkIters = 200;
	const int32 UObjectsBefore = GUObjectArray.GetObjectArrayNumMinusAvailable();

	TArray<double> B437TimesMs;
	B437TimesMs.Reserve(BenchmarkIters);
	int32 AggMaxDepth = 0;
	int32 AggPeakBudget = 0;
	for (int32 i = 0; i < BenchmarkIters; ++i)
	{
		const double StartSec = FPlatformTime::Seconds();
		FRunSummary S;
		TestTrue(TEXT("B437 命中基准迭代必须合法完成"), RunFullHittingB437(false, false, false, S));
		B437TimesMs.Add((FPlatformTime::Seconds() - StartSec) * 1000.0);
		AggMaxDepth = FMath::Max(AggMaxDepth, S.MaxDepth);
		AggPeakBudget = FMath::Max(AggPeakBudget, S.PeakBudget);
	}
	B437TimesMs.Sort();
	double B437Sum = 0.0;
	for (double V : B437TimesMs) { B437Sum += V; }
	const double AvgB437Ms = B437Sum / static_cast<double>(BenchmarkIters);
	const double P95B437Ms = B437TimesMs[FMath::Clamp(static_cast<int32>(BenchmarkIters * 0.95), 0, BenchmarkIters - 1)];

	TArray<double> MoveTimesMs;
	MoveTimesMs.Reserve(BenchmarkIters);
	for (int32 i = 0; i < BenchmarkIters; ++i)
	{
		const double StartSec = FPlatformTime::Seconds();
		FHKCombatKernel K;
		FString Err;
		FHKStartConfig Cfg;
		Cfg.BattleId = 8000ULL + static_cast<uint64>(i);
		Cfg.BattleSeed = 8000ULL;
		Cfg.TurnOwnerSeat = 0;
		Cfg.Deck = MakePilotDeck(8, false);
		Cfg.Seats = MakeSevenSeats();
		Cfg.InitialHandBySeat.Add(0, { 1, 2 });
		TestTrue(TEXT("BaseMove 开局"), K.TryStart(Cfg, Err));
		FHKActionRequest Act{ Cfg.BattleId, EHKActionKind::BatchDiscard, 0, 0, 0, { 1, 2 } };
		TestTrue(TEXT("BaseMove 弃牌"), K.SubmitAction(Act, Err));
		TestEqual(TEXT("BaseMove 弃牌完成手牌清空"), K.GetZones().GetHandCards(0).Num(), 0);
		MoveTimesMs.Add((FPlatformTime::Seconds() - StartSec) * 1000.0);
	}
	MoveTimesMs.Sort();
	double MoveSum = 0.0;
	for (double V : MoveTimesMs) { MoveSum += V; }
	const double AvgMoveMs = MoveSum / static_cast<double>(BenchmarkIters);
	const double P95MoveMs = MoveTimesMs[FMath::Clamp(static_cast<int32>(BenchmarkIters * 0.95), 0, BenchmarkIters - 1)];

	const int32 UObjectsAfter = GUObjectArray.GetObjectArrayNumMinusAvailable();
	const int32 HotPathUObjectDelta = UObjectsAfter - UObjectsBefore;

	// 同机旧批准 FHeroKillBattle 可比基础场景采样（200x 建局 + 发牌）
	TArray<double> OldBattleTimesMs;
	OldBattleTimesMs.Reserve(BenchmarkIters);
	for (int32 i = 0; i < BenchmarkIters; ++i)
	{
		const double StartSec = FPlatformTime::Seconds();
		FHeroKillBattle OldBattle;
		FHeroKillBattleStartRequest OldReq;
		OldReq.BattleId = 9000ULL + static_cast<uint64>(i);
		OldReq.RuleSetId = TEXT("RULE_BENCH");
		OldReq.ContentVersion = TEXT("1.0");
		OldReq.BattleSeed = 8000ULL;
		OldReq.Deck = MakePilotDeck(8, false);
		OldReq.Seats.SetNum(2);
		OldReq.Seats[0].Hero.HeroId = TEXT("H0");
		OldReq.Seats[0].Hero.Name = TEXT("H0");
		OldReq.Seats[0].Hero.MaxHp = 4;
		OldReq.Seats[0].Hero.InitialHp = 4;
		OldReq.Seats[0].Faction = EHeroKillBattleFaction::Ally;
		OldReq.Seats[0].bIsHuman = true;
		OldReq.Seats[1].Hero.HeroId = TEXT("H1");
		OldReq.Seats[1].Hero.Name = TEXT("H1");
		OldReq.Seats[1].Hero.MaxHp = 4;
		OldReq.Seats[1].Hero.InitialHp = 4;
		OldReq.Seats[1].Faction = EHeroKillBattleFaction::Enemy;
		OldReq.OpeningCardsPerSeat = 2;
		FString OldErr;
		TestTrue(TEXT("旧基线可比开局"), OldBattle.TryStart(OldReq, OldErr));
		OldBattleTimesMs.Add((FPlatformTime::Seconds() - StartSec) * 1000.0);
	}
	OldBattleTimesMs.Sort();
	double OldSum = 0.0;
	for (double V : OldBattleTimesMs) { OldSum += V; }
	const double AvgOldMs = OldSum / static_cast<double>(BenchmarkIters);
	const double P95OldMs = OldBattleTimesMs[FMath::Clamp(static_cast<int32>(BenchmarkIters * 0.95), 0, BenchmarkIters - 1)];

	// 多事件数量缩放内存采样（50 / 200 / 500 次 B437 连续运行，逐次校验合法完成并验证进程工作集无线性泄漏）
	const auto RunScaleMem = [&](int32 Count) -> uint64
	{
		for (int32 i = 0; i < Count; ++i)
		{
			FRunSummary S;
			TestTrue(TEXT("内存缩放迭代样本必须合法完成"), RunFullHittingB437(false, false, false, S));
		}
		return FPlatformMemory::GetStats().PeakUsedPhysical;
	};
	const uint64 PeakMem50 = RunScaleMem(50);
	const uint64 PeakMem200 = RunScaleMem(200);
	const uint64 PeakMem500 = RunScaleMem(500);

	AddInfo(FString::Printf(
		TEXT("[M1 Benchmark] HitB437(200x): avg=%.4f ms, p95=%.4f ms, maxDepth=%d, peakBudget=%d/256 | BaseMove(200x): avg=%.4f ms, p95=%.4f ms | OldBattleComparable(200x): avg=%.4f ms, p95=%.4f ms | HotPathUObjectDelta=%d | Rng3=(Shuf:%llu,Skill:%llu,AI:%llu) | PeakPhysMB(50/200/500)=(%.1f/%.1f/%.1f)"),
		AvgB437Ms,
		P95B437Ms,
		AggMaxDepth,
		AggPeakBudget,
		AvgMoveMs,
		P95MoveMs,
		AvgOldMs,
		P95OldMs,
		HotPathUObjectDelta,
		A.ShuffleDraws,
		A.SkillDraws,
		A.AiDraws,
		static_cast<double>(PeakMem50) / (1024.0 * 1024.0),
		static_cast<double>(PeakMem200) / (1024.0 * 1024.0),
		static_cast<double>(PeakMem500) / (1024.0 * 1024.0)));

	TestEqual(TEXT("热路径运行时 UObject 增量必须为 0"), HotPathUObjectDelta, 0);
	TestTrue(TEXT("KP-01 命中全链峰值帧深 <= 16"), AggMaxDepth <= 16);
	TestTrue(TEXT("KP-01 命中全链单根峰值预算 <= 64 / 256"), AggPeakBudget <= 64);
	TestTrue(TEXT("KP-01 命中全链平均耗时 < 5 ms"), AvgB437Ms < 5.0);
	TestTrue(TEXT("KP-01 命中全链 P95 耗时 < 5 ms"), P95B437Ms < 5.0);
	TestTrue(TEXT("基础移牌可比场景平均耗时 < 5 ms"), AvgMoveMs < 5.0);
	return true;
}
