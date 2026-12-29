// 版权与工程归属：HeroKill
// 职责：核销 HK-CORE-006 Step 28C-05（05.16～05.28）跨类型帧混栈、同种请求跨帧路由、实时候选重建、全帧类终局清空、JSON/Core 测试保留号全拒绝（05.26）与 S21 末项约束。
// 依赖：AutomationTest、HKControlledNestingKernel.h、HeroKillGameDataLoader.h、HeroKillSkillCapabilityQuery.h。
// 生命周期边界：仅 WITH_DEV_AUTOMATION_TESTS 下运行，临时 JSON 目录随测试结束自动删除。

#include "CoreMinimal.h"
#include "HAL/FileManager.h"
#include "Kernel/HKControlledNestingKernel.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Skills/HeroKillSkillCapabilityQuery.h"
#include "StaticData/HeroKillGameDataLoader.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28C05BTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FHKAtomicStartConfig MakeConfigWithDeck(int32 SeatCount = 4)
	{
		FHKAtomicStartConfig Cfg;
		Cfg.BattleId = 502ULL;
		Cfg.BattleSeed = 67890ULL;
		Cfg.TurnOwnerSeat = 0;
		for (int32 s = 0; s < SeatCount; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s % 2 == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 4; Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		Cfg.Deck.DeckId = TEXT("M2_DECK");
		Cfg.Deck.Name = TEXT("M2测试牌堆");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.ExpectedTotalCount = 6;
		Cfg.Deck.bShuffle = false;
		for (int32 i = 1; i <= 6; ++i)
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

	bool CopyDemoDirForNegativeJson(const FString& TempRoot)
	{
		const FString SrcRoot = FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir();
		const TArray<FString> Files = {
			TEXT("Rules/demo_rules.json"),
			TEXT("Cards/demo_cards.json"),
			TEXT("Decks/demo_deck.json"),
			TEXT("Heroes/demo_heroes.json"),
			TEXT("Skills/demo_skills.json"),
			TEXT("Seals/Main/demo_main_seals.json"),
			TEXT("Seals/Support/demo_support_seals.json")
		};
		IFileManager& FM = IFileManager::Get();
		for (const FString& Rel : Files)
		{
			const FString Src = FPaths::Combine(SrcRoot, Rel);
			if (!FM.FileExists(*Src)) continue;
			const FString Dst = FPaths::Combine(TempRoot, Rel);
			FM.MakeDirectory(*FPaths::GetPath(Dst), true);
			if (FM.Copy(*Dst, *Src) != COPY_OK) return false;
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_16Test, "HeroKill.S28C05.05_16.CrossTypeFramesStrikeWindowJudgmentWindow", HeroKillS28C05BTests::Flags)
bool FHeroKillS28C05_16Test::RunTest(const FString& Parameters)
{
	// 以新内核跨类型帧验证：Strike -> AtomicWindow(Kind=1) -> Judgment -> AtomicWindow(Kind=2)
	FHKAtomicStartConfig Cfg = HeroKillS28C05BTests::MakeConfigWithDeck(4);
	FHKAtomicSourceBehavior W1;
	W1.Registration.OwnerSeat = 0; W1.Registration.SkillId = TEXT("W1_PUSH_JUDGE");
	W1.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; W1.Registration.ControlledTestKind = 1;
	W1.Registration.bMandatory = true;
	FHKAtomicEffectStep PushJudge; PushJudge.HandlerId = TEXT("EFF_TEST_PUBLISH_FACT");
	PushJudge.PushChildFrameKind = EHKAtomicFrameKind::Judgment; PushJudge.PublishTestKind = 2;
	W1.MainEffects.Add(PushJudge);

	FHKAtomicSourceBehavior W2;
	W2.Registration.OwnerSeat = 1; W2.Registration.SkillId = TEXT("W2_PAUSE");
	W2.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; W2.Registration.ControlledTestKind = 2;
	W2.Registration.bMandatory = false; W2.bAskConfirm = true;
	FHKAtomicEffectStep Noop; Noop.HandlerId = TEXT("EFF_NOOP");
	W2.MainEffects.Add(Noop);
	Cfg.SourceBehaviors = { W1, W2 };

	FHKAtomicKernel Kernel; FString Err;
	TestTrue(TEXT("开局成功"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
	TestTrue(TEXT("压入 Strike 根帧引出混栈"), Kernel.TestOnly_StartTypedRootFrame(EHKAtomicFrameKind::Strike, 0, 1, 1, false, Err));
	TestTrue(TEXT("混栈深处挂起于 W2"), Kernel.GetOpenRequest().bOpen && Kernel.GetFrameStackDepth() >= 4);

	const FHKDecisionRequest Req = Kernel.GetOpenRequest();
	TestTrue(TEXT("外层提交应答恢复全混栈"), Kernel.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::AtomicWindow, true }, Err));
	TestEqual(TEXT("混栈全部退尽"), Kernel.GetFrameStackDepth(), 0);
	int32 ResumeCount = 0;
	for (const FHKTraceEntry& T : Kernel.GetTraceLog()) if (T.Tag == TEXT("BIZ_RESUME")) ++ResumeCount;
	TestEqual(TEXT("Strike 与 Judgment 父帧各恢复一次"), ResumeCount, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_17Test, "HeroKill.S28C05.05_17.UnknownFrameNoProgressStallAndGenericCompat", HeroKillS28C05BTests::Flags)
bool FHeroKillS28C05_17Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05BTests::MakeConfigWithDeck(2);
	FString Err;

	FHKAtomicKernel UnknownK;
	UnknownK.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	UnknownK.TestOnly_StartTypedRootFrame(EHKAtomicFrameKind::UnknownProbe, 0, 1, 0, false, Err);
	TestEqual(TEXT("未知帧种类触发 InvalidFrameState"), UnknownK.GetFaultInfo().Code, EHKFaultCode::InvalidFrameState);

	FHKAtomicKernel StallK;
	StallK.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	StallK.TestOnly_StartTypedRootFrame(EHKAtomicFrameKind::Generic, 0, 1, 0, true, Err);
	TestEqual(TEXT("无进度停滞触发 NoProgressStall"), StallK.GetFaultInfo().Code, EHKFaultCode::NoProgressStall);

	FHKAtomicKernel GenericK;
	GenericK.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	GenericK.TestOnly_StartTypedRootFrame(EHKAtomicFrameKind::Generic, 0, 1, 0, false, Err);
	TestTrue(TEXT("Generic 骨架仍兼容等待并可完成"), GenericK.GetOpenRequest().bOpen);
	const FHKDecisionRequest Req = GenericK.GetOpenRequest();
	TestTrue(TEXT("Generic 应答完成"), GenericK.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::Generic, true }, Err));
	TestEqual(TEXT("Generic 退出后栈空"), GenericK.GetFrameStackDepth(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_18Test, "HeroKill.S28C05.05_18.SameRequestKindIsolatedByFrameKind", HeroKillS28C05BTests::Flags)
bool FHeroKillS28C05_18Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05BTests::MakeConfigWithDeck(2);
	FHKAtomicSourceBehavior Beh;
	Beh.Registration.OwnerSeat = 0; Beh.Registration.SkillId = TEXT("WIN_OPT");
	Beh.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; Beh.Registration.ControlledTestKind = 1;
	Beh.Registration.bMandatory = false; Beh.bAskConfirm = true;
	FHKAtomicEffectStep Eff; Eff.HandlerId = TEXT("EFF_NOOP"); Eff.bAskChoiceBeforeFinish = true;
	Beh.MainEffects.Add(Eff);
	Cfg.SourceBehaviors = { Beh };

	FHKAtomicKernel Kernel; FString Err;
	Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	FHKFactParticipants Parts; Parts.ActorSeat = 0;
	Kernel.TestOnly_SubmitControlledRootFact(1, 0, Parts, Err);

	// 1. AtomicWindow 发出的 SkillConfirm：传入 SkillTrigger 预期帧必须拒绝
	FHKDecisionRequest Req = Kernel.GetOpenRequest();
	TestEqual(TEXT("当前为 AtomicWindow 发出 SkillConfirm"), Kernel.GetOpenRequestFrameKind(), EHKAtomicFrameKind::AtomicWindow);
	TestFalse(TEXT("错帧种类 SkillTrigger 拒绝并保留原问"),
		Kernel.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::SkillTrigger, true }, Err));
	TestTrue(TEXT("原问仍有效"), Kernel.GetOpenRequest().bOpen);
	TestTrue(TEXT("正确帧种类 AtomicWindow 接受"),
		Kernel.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::AtomicWindow, true }, Err));

	// 2. SkillTrigger 发出的 SkillConfirm：传入 AtomicWindow 预期帧必须拒绝
	Req = Kernel.GetOpenRequest();
	TestEqual(TEXT("当前为 SkillTrigger 发出 SkillConfirm"), Kernel.GetOpenRequestFrameKind(), EHKAtomicFrameKind::SkillTrigger);
	TestFalse(TEXT("错帧种类 AtomicWindow 拒绝"),
		Kernel.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::AtomicWindow, true }, Err));
	TestTrue(TEXT("正确帧种类 SkillTrigger 接受"),
		Kernel.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::SkillTrigger, true }, Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_19Test, "HeroKill.S28C05.05_19.RealtimeCardSelectRebuildAndLeaveReturnTokenRefresh", HeroKillS28C05BTests::Flags)
bool FHeroKillS28C05_19Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05BTests::MakeConfigWithDeck(2);
	Cfg.InitialHandBySeat.Add(1, { 1, 2, 3 });
	FHKAtomicKernel Kernel; FString Err;
	TestTrue(TEXT("开局成功"), Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
	TestTrue(TEXT("启动可让位选牌帧"), Kernel.TestOnly_StartCardSelectFrame(0, 1, true, Err));

	const FHKDecisionRequest OldReq = Kernel.GetOpenRequest();
	TestEqual(TEXT("初始 3 张盲牌候选"), OldReq.Options.Num(), 3);
	TestEqual(TEXT("盲牌不泄实体 ID"), OldReq.Options[0].PublicEntityCardId, FHeroKillEntityCard::InvalidEntityCardId);

	// 移走 2 张再让位重建，只剩 1 张且序号与全套令牌刷新
	TestTrue(TEXT("移走牌 2"), Kernel.TestOnly_MoveCard(2, FHeroKillCardLocation::MakeDiscardPile(), Err));
	TestTrue(TEXT("移走牌 3"), Kernel.TestOnly_MoveCard(3, FHeroKillCardLocation::MakeDiscardPile(), Err));
	TestTrue(TEXT("让位触发重算"), Kernel.TestOnly_TryYieldWithChildFact(1, Err));

	const FHKDecisionRequest NewReq = Kernel.GetOpenRequest();
	TestEqual(TEXT("重算后仅展示实时 1 张"), NewReq.Options.Num(), 1);
	TestTrue(TEXT("RequestSeq 刷新"), NewReq.RequestSeq > OldReq.RequestSeq);
	TestNotEqual(TEXT("令牌全量重签"), NewReq.Options[0].OpaqueToken, OldReq.Options[0].OpaqueToken);

	// 实体 2 离区再返回后，重算重新合法出现并分配新令牌
	TestTrue(TEXT("牌 2 重返手牌"), Kernel.TestOnly_MoveCard(2, FHeroKillCardLocation::MakeHand(1), Err));
	TestTrue(TEXT("再次让位触发重算"), Kernel.TestOnly_TryYieldWithChildFact(1, Err));
	TestEqual(TEXT("离区重返后实时集合为 2 张"), Kernel.GetOpenRequest().Options.Num(), 2);
	TestEqual(TEXT("两次恢复均已清理让位记录"), Kernel.GetSuspendedRequestCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_20Test, "HeroKill.S28C05.05_20.EmptiedPoolLawfulClosureZeroEmptyRequest", HeroKillS28C05BTests::Flags)
bool FHeroKillS28C05_20Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05BTests::MakeConfigWithDeck(2);
	Cfg.InitialHandBySeat.Add(1, { 1 });
	FHKAtomicKernel Kernel; FString Err;
	Kernel.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	Kernel.TestOnly_StartCardSelectFrame(0, 1, true, Err);
	TestTrue(TEXT("移空目标手牌"), Kernel.TestOnly_MoveCard(1, FHeroKillCardLocation::MakeDiscardPile(), Err));
	TestTrue(TEXT("让位返回后空集合法关闭"), Kernel.TestOnly_TryYieldWithChildFact(1, Err));
	TestFalse(TEXT("零空请求"), Kernel.GetOpenRequest().bOpen);
	TestEqual(TEXT("选牌帧合法退出"), Kernel.GetFrameStackDepth(), 0);
	TestEqual(TEXT("空集关闭也清理让位记录"), Kernel.GetSuspendedRequestCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_21Test, "HeroKill.S28C05.05_21.YieldAuthorizationAndCrossSeqTokenRejection", HeroKillS28C05BTests::Flags)
bool FHeroKillS28C05_21Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05BTests::MakeConfigWithDeck(2);
	Cfg.InitialHandBySeat.Add(1, { 1, 2 });
	FHKAtomicKernel NoYieldK; FString Err;
	NoYieldK.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	NoYieldK.TestOnly_StartCardSelectFrame(0, 1, false, Err);
	const uint64 OrigSeq = NoYieldK.GetOpenRequest().RequestSeq;
	TestFalse(TEXT("未授权让位必须拒绝"), NoYieldK.TestOnly_TryYieldWithChildFact(1, Err));
	TestEqual(TEXT("拒绝后原开放请求不变"), NoYieldK.GetOpenRequest().RequestSeq, OrigSeq);

	// 交叉令牌：OldSeq + NewToken 与 NewSeq + OldToken 均拒绝
	FHKAtomicKernel YieldK;
	YieldK.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	YieldK.TestOnly_StartCardSelectFrame(0, 1, true, Err);
	const FHKDecisionRequest OldReq = YieldK.GetOpenRequest();
	YieldK.TestOnly_TryYieldWithChildFact(1, Err);
	const FHKDecisionRequest NewReq = YieldK.GetOpenRequest();

	TestFalse(TEXT("OldSeq + NewToken 拒绝"),
		YieldK.SubmitDecision({ NewReq.BattleId, OldReq.RequestSeq, NewReq.ResponderSeat, NewReq.Kind, EHKAtomicFrameKind::CardSelect, true, false, NewReq.Options[0].OpaqueToken }, Err));
	TestFalse(TEXT("NewSeq + OldToken 拒绝"),
		YieldK.SubmitDecision({ NewReq.BattleId, NewReq.RequestSeq, NewReq.ResponderSeat, NewReq.Kind, EHKAtomicFrameKind::CardSelect, true, false, OldReq.Options[0].OpaqueToken }, Err));
	TestTrue(TEXT("NewSeq + NewToken 通过"),
		YieldK.SubmitDecision({ NewReq.BattleId, NewReq.RequestSeq, NewReq.ResponderSeat, NewReq.Kind, EHKAtomicFrameKind::CardSelect, true, false, NewReq.Options[0].OpaqueToken }, Err));

	// 让位预算不足失败必须保留原开放请求且不封口（M2-R1-06 / 05.21）
	FHKAtomicKernel BudgetFailK;
	FHKAtomicStartConfig TightCfg = Cfg; TightCfg.MaxRootBudget = 1;
	BudgetFailK.TryStartWithTestPrivilege(TightCfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	BudgetFailK.TestOnly_StartCardSelectFrame(0, 1, true, Err);
	const uint64 TightOrigSeq = BudgetFailK.GetOpenRequest().RequestSeq;
	TestFalse(TEXT("让位预算不足原子拒绝"), BudgetFailK.TestOnly_TryYieldWithChildFact(1, Err));
	TestEqual(TEXT("让位预算不足不封口"), BudgetFailK.GetOutcome(), EHKBattleOutcome::InProgress);
	TestTrue(TEXT("让位预算不足原开放请求完整保留"), BudgetFailK.GetOpenRequest().bOpen && BudgetFailK.GetOpenRequest().RequestSeq == TightOrigSeq);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_22Test, "HeroKill.S28C05.05_22.AllTwelveFrameKindsTerminalCleanupZeroDeathClear", HeroKillS28C05BTests::Flags)
bool FHeroKillS28C05_22Test::RunTest(const FString& Parameters)
{
	const EHKAtomicFrameKind AllKinds[12] = {
		EHKAtomicFrameKind::Generic, EHKAtomicFrameKind::TurnPhase, EHKAtomicFrameKind::DelayedCard,
		EHKAtomicFrameKind::Judgment, EHKAtomicFrameKind::Strike, EHKAtomicFrameKind::Damage,
		EHKAtomicFrameKind::Dying, EHKAtomicFrameKind::Trick, EHKAtomicFrameKind::SkillTrigger,
		EHKAtomicFrameKind::CardSelect, EHKAtomicFrameKind::Interaction, EHKAtomicFrameKind::AtomicWindow
	};
	for (EHKAtomicFrameKind Kind : AllKinds)
	{
		FHKAtomicStartConfig Cfg = HeroKillS28C05BTests::MakeConfigWithDeck(2);
		Cfg.InitialHandBySeat.Add(1, { 1 });
		FHKAtomicKernel K; FString Err;
		K.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
		if (Kind == EHKAtomicFrameKind::CardSelect) K.TestOnly_StartCardSelectFrame(0, 1, true, Err);
		else if (Kind == EHKAtomicFrameKind::AtomicWindow || Kind == EHKAtomicFrameKind::SkillTrigger)
		{
			FHKAtomicSourceBehavior B;
			B.Registration.OwnerSeat = 0; B.Registration.SkillId = TEXT("T"); B.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact;
			B.Registration.ControlledTestKind = 1; B.bAskConfirm = (Kind == EHKAtomicFrameKind::AtomicWindow);
			FHKAtomicEffectStep E; E.HandlerId = TEXT("EFF_NOOP"); E.bAskChoiceBeforeFinish = (Kind == EHKAtomicFrameKind::SkillTrigger);
			B.MainEffects.Add(E);
			Cfg.SourceBehaviors = { B };
			K.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
			FHKFactParticipants P; P.ActorSeat = 0;
			K.TestOnly_SubmitControlledRootFact(1, 0, P, Err);
		}
		else
		{
			K.TestOnly_StartTypedRootFrame(Kind, 0, 1, 0, false, Err);
		}
		K.TestOnly_ForceTerminal(EHKBattleOutcome::EnemyWin, TEXT("TerminalProbe"));
		TestEqual(TEXT("终局后帧栈清空"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("终局后池槽全释放"), K.GetActivePoolCount(), 0);
		TestEqual(TEXT("终局后让位记录清空"), K.GetSuspendedRequestCount(), 0);
		TestFalse(TEXT("终局后无开放请求"), K.GetOpenRequest().bOpen);
		TestEqual(TEXT("终局禁触发死亡清区"), K.GetDeathZoneClearCount(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_23Test, "HeroKill.S28C05.05_23.NonTerminalSourceDeathB76VsExplicitB289Exception", HeroKillS28C05BTests::Flags)
bool FHeroKillS28C05_23Test::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillS28C05BTests::MakeConfigWithDeck(4);
	FHKAtomicSourceBehavior Beh;
	Beh.Registration.OwnerSeat = 0; Beh.Registration.SkillId = TEXT("B289_EXEMPT");
	Beh.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; Beh.Registration.ControlledTestKind = 1;
	Beh.Registration.bMandatory = true;
	FHKAtomicEffectStep Step0; Step0.HandlerId = TEXT("EFF_TEST_PUBLISH_FACT"); Step0.PublishTestKind = 2;
	FHKAtomicEffectStep Step1; Step1.HandlerId = TEXT("EFF_NOOP"); Step1.bExemptSourceDeathB289 = true;
	Beh.MainEffects = { Step0, Step1 };

	FHKAtomicSourceBehavior Child;
	Child.Registration.OwnerSeat = 1; Child.Registration.SkillId = TEXT("PAUSE2");
	Child.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; Child.Registration.ControlledTestKind = 2;
	Child.bAskConfirm = true;
	FHKAtomicEffectStep Noop; Noop.HandlerId = TEXT("EFF_NOOP"); Child.MainEffects.Add(Noop);
	Cfg.SourceBehaviors = { Beh, Child };

	FHKAtomicKernel K; FString Err;
	K.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	FHKFactParticipants P; P.ActorSeat = 0;
	K.TestOnly_SubmitControlledRootFact(1, 0, P, Err);
	K.TestOnly_MarkSeatDeadNonTerminal(0);
	const FHKDecisionRequest Req = K.GetOpenRequest();
	K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::None, true }, Err);
	TestEqual(TEXT("仅明文 B289 豁免单项继续执行"), K.GetEffectExecCount(TEXT("B289_EXEMPT:Main:1")), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_24Test, "HeroKill.S28C05.05_24.MultiProjectionZeroExtraBudgetAndSubPackageOneSlot", HeroKillS28C05BTests::Flags)
bool FHeroKillS28C05_24Test::RunTest(const FString& Parameters)
{
	// 同一提交链：4 投影单事实包（经公开 SubmitBusinessFactPackage）共占 1 格 + 触发 1 个技能帧(+1) + 挂起等待(0) = 精确 2 格（M2-R1-08 / 05.24）
	FHKAtomicStartConfig Cfg = HeroKillS28C05BTests::MakeConfigWithDeck(2);
	FHKAtomicSourceBehavior Listener;
	Listener.Registration.OwnerSeat = 1; Listener.Registration.SkillId = TEXT("ON_H09");
	Listener.Registration.ListenMoment = EHKAtomicMoment::H09; Listener.Registration.bMandatory = false;
	Listener.bAskConfirm = true;
	FHKAtomicEffectStep Noop; Noop.HandlerId = TEXT("EFF_NOOP"); Listener.MainEffects.Add(Noop);
	Cfg.SourceBehaviors = { Listener };

	FHKAtomicKernel K; FString Err;
	TestTrue(TEXT("普通模式 256 预算开局成功"), K.TryStart(Cfg, Err));
	FHKFactParticipants Parts; Parts.OriginalSourceSeat = 0; Parts.AffectedSeat = 1; Parts.FinalDamagedSeat = 1;
	TArray<FHKAtomicFactRecord> Projs;
	TestTrue(TEXT("构造四投影"), FHKAtomicFactBuilder::TryBuildMultiPointDamageProjections(Cfg.BattleId, 1ULL, 0ULL, 10ULL, 50ULL, 100ULL, Parts, 2, Projs, Err));
	TestTrue(TEXT("单包四投影经公开业务入口提交"), K.SubmitBusinessFactPackage(Projs, Err));
	TestEqual(TEXT("四投影单包挂起前仅消耗 1 格根预算"), K.GetBudgetState().UsedCount, 1);
	K.Advance();
	TestEqual(TEXT("等待期间重复 Advance 零预算增量"), K.GetBudgetState().UsedCount, 1);

	const FHKDecisionRequest Req = K.GetOpenRequest();
	TestTrue(TEXT("确认发动压入 1 个子帧"), K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::AtomicWindow, true }, Err));
	int32 RootDoneBudget = -1;
	for (const FHKTraceEntry& T : K.GetTraceLog()) if (T.Tag == TEXT("Q04_ROOT_DONE")) RootDoneBudget = T.Value;
	TestEqual(TEXT("四投影单包(1)+子技能帧(1)=精确 2 格可对账"), RootDoneBudget, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_25Test, "HeroKill.S28C05.05_25.RemoveMidSubscriptionDropsDescendantsAndDeterministicTrace", HeroKillS28C05BTests::Flags)
bool FHeroKillS28C05_25Test::RunTest(const FString& Parameters)
{
	auto RunWithMid = [](bool bIncludeMid) -> FString
	{
		FHKAtomicStartConfig Cfg = HeroKillS28C05BTests::MakeConfigWithDeck(4);
		FHKAtomicSourceBehavior Top; Top.Registration.OwnerSeat = 0; Top.Registration.SkillId = TEXT("TOP");
		Top.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; Top.Registration.ControlledTestKind = 1; Top.Registration.bMandatory = true;
		FHKAtomicEffectStep S1; S1.HandlerId = TEXT("EFF_TEST_PUBLISH_FACT"); S1.PublishTestKind = 2; Top.MainEffects.Add(S1);
		FHKAtomicSourceBehavior Indep; Indep.Registration.OwnerSeat = 3; Indep.Registration.SkillId = TEXT("INDEP");
		Indep.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; Indep.Registration.ControlledTestKind = 1; Indep.Registration.bMandatory = true;
		FHKAtomicEffectStep SN; SN.HandlerId = TEXT("EFF_NOOP"); Indep.MainEffects.Add(SN);
		Cfg.SourceBehaviors = { Top, Indep };
		if (bIncludeMid)
		{
			FHKAtomicSourceBehavior Mid; Mid.Registration.OwnerSeat = 1; Mid.Registration.SkillId = TEXT("MID");
			Mid.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; Mid.Registration.ControlledTestKind = 2; Mid.Registration.bMandatory = true;
			FHKAtomicEffectStep S2; S2.HandlerId = TEXT("EFF_TEST_PUBLISH_FACT"); S2.PublishTestKind = 3; Mid.MainEffects.Add(S2);
			FHKAtomicSourceBehavior Leaf; Leaf.Registration.OwnerSeat = 2; Leaf.Registration.SkillId = TEXT("LEAF");
			Leaf.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; Leaf.Registration.ControlledTestKind = 3; Leaf.Registration.bMandatory = true;
			Leaf.MainEffects.Add(SN);
			Cfg.SourceBehaviors.Add(Mid);
			Cfg.SourceBehaviors.Add(Leaf);
		}
		FHKAtomicKernel K; FString Err;
		K.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
		FHKFactParticipants P; P.ActorSeat = 0;
		K.TestOnly_SubmitControlledRootFact(1, 0, P, Err);
		FString Out;
		for (const FHKTraceEntry& T : K.GetTraceLog()) if (T.Tag == TEXT("EFF_EXEC")) Out += T.Detail + TEXT(";");
		return Out;
	};
	const FString WithMidA = RunWithMid(true);
	const FString WithMidB = RunWithMid(true);
	const FString WithoutMid = RunWithMid(false);
	TestEqual(TEXT("同配置重复运行轨迹完全一致"), WithMidA, WithMidB);
	TestTrue(TEXT("含中层时 LEAF 存在"), WithMidA.Contains(TEXT("LEAF:Main:0")));
	TestFalse(TEXT("移除中层后 LEAF 自然消失"), WithoutMid.Contains(TEXT("LEAF:Main:0")));
	TestTrue(TEXT("独立分支 INDEP 不丢失"), WithoutMid.Contains(TEXT("INDEP:Main:0")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_26Test, "HeroKill.S28C05.05_26.FullRejectionOfReservedTestHandlersAcrossJsonAndCore", HeroKillS28C05BTests::Flags)
bool FHeroKillS28C05_26Test::RunTest(const FString& Parameters)
{
	// 1. TestKind 0/17 拒绝，1/16 受限许可通过
	FHKAtomicFactRecord OutFact; FString Err; FHKFactParticipants Parts; Parts.ActorSeat = 0;
	const FHKTestPrivilegeToken Priv = FHKTestPrivilegeToken::GrantForAutomation();
	TestFalse(TEXT("TestKind=0 拒绝"), FHKAtomicFactBuilder::TryBuildControlledTestFact(Priv, 0, 0, 1, 1, 0, 1, 1, Parts, OutFact, Err));
	TestFalse(TEXT("TestKind=17 拒绝"), FHKAtomicFactBuilder::TryBuildControlledTestFact(Priv, 17, 0, 1, 1, 0, 1, 1, Parts, OutFact, Err));
	TestTrue(TEXT("TestKind=1 通过"), FHKAtomicFactBuilder::TryBuildControlledTestFact(Priv, 1, 0, 1, 1, 0, 1, 1, Parts, OutFact, Err));
	TestTrue(TEXT("TestKind=16 通过"), FHKAtomicFactBuilder::TryBuildControlledTestFact(Priv, 16, 0, 1, 1, 0, 1, 1, Parts, OutFact, Err));

	// 2. 普通 Core 开局与注册表拒绝测试保留号
	FHKAtomicStartConfig NormalCfg = HeroKillS28C05BTests::MakeConfigWithDeck(2);
	FHKAtomicSourceBehavior BadBeh;
	BadBeh.Registration.OwnerSeat = 0; BadBeh.Registration.SkillId = TEXT("BAD_NORMAL");
	BadBeh.Registration.HandlerId = TEXT("EFF_TEST_PUBLISH_FACT");
	BadBeh.Registration.ListenMoment = EHKAtomicMoment::H09;
	NormalCfg.SourceBehaviors = { BadBeh };
	FHKAtomicKernel NormalKernel;
	TestFalse(TEXT("普通开局拒绝 EFF_TEST_PUBLISH_FACT"), NormalKernel.TryStart(NormalCfg, Err));
	TestFalse(TEXT("普通开局拒绝后未启动"), NormalKernel.IsStarted());

	FHKSourceRegistry Reg; uint64 Id = 0ULL; uint32 Gen = 0U;
	TestFalse(TEXT("普通注册表拒绝测试保留处理器"), Reg.TryRegisterSource(BadBeh.Registration, 1ULL, Id, Gen, Err));

	// 普通模式修改 256 预算与运行中重开均必须拒绝（M2-R1-06）
	FHKAtomicStartConfig BadBudgetCfg = HeroKillS28C05BTests::MakeConfigWithDeck(2);
	BadBudgetCfg.MaxRootBudget = 512;
	TestFalse(TEXT("普通开局禁止将预算改为 512"), NormalKernel.TryStart(BadBudgetCfg, Err));
	FHKAtomicStartConfig GoodNormalCfg = HeroKillS28C05BTests::MakeConfigWithDeck(2);
	TestTrue(TEXT("合法普通开局成功"), NormalKernel.TryStart(GoodNormalCfg, Err));
	TestFalse(TEXT("运行中禁止重开"), NormalKernel.TryStart(GoodNormalCfg, Err));

	// 3. 正式/演示 JSON（先验未改基线通过，再验规则/牌/技能/辅印/时机精准变异与诊断，M2-R1-08）
	{
		const FHeroKillDataLoadResult BaselineRes = FHeroKillGameDataLoader::LoadAndValidateBatch(
			FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir(), FHeroKillDataBatchRequest());
		TestTrue(TEXT("未变异演示基线必须加载通过"), BaselineRes.bSuccess);
	}
	auto TestJsonMutation = [this](const FString& RelFile, const FString& FindStr, const FString& ReplaceStr, const FString& ExpectedField, const TCHAR* Label)
	{
		const FString TempDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Temp"), FString::Printf(TEXT("HK_0526_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
		TestTrue(TEXT("复制演示数据目录"), HeroKillS28C05BTests::CopyDemoDirForNegativeJson(TempDir));
		const FString TargetFile = FPaths::Combine(TempDir, RelFile);
		FString Content;
		const bool bLoaded = FFileHelper::LoadFileToString(Content, *TargetFile);
		TestTrue(FString::Printf(TEXT("%s 成功读取目标 JSON"), Label), bLoaded);
		if (bLoaded)
		{
			const int32 ReplacedCnt = Content.ReplaceInline(*FindStr, *ReplaceStr, ESearchCase::CaseSensitive);
			TestTrue(FString::Printf(TEXT("%s 确实发生锚点替换"), Label), ReplacedCnt > 0);
			TestTrue(FString::Printf(TEXT("%s 写回变异 JSON"), Label), FFileHelper::SaveStringToFile(Content, *TargetFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));

			FHeroKillDataBatchRequest Req;
			const FHeroKillDataLoadResult Res = FHeroKillGameDataLoader::LoadAndValidateBatch(TempDir, Req);
			TestFalse(FString::Printf(TEXT("%s 必须整批拒绝"), Label), Res.bSuccess);
			const bool bDiagMatched = Res.Diagnostics.ContainsByPredicate([&](const FHeroKillDataDiagnostic& D)
			{
				return D.FieldName.Contains(ExpectedField);
			});
			TestTrue(FString::Printf(TEXT("%s 命中预期诊断字段 %s"), Label, *ExpectedField), bDiagMatched);
		}
		IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	};

	TestJsonMutation(TEXT("Rules/demo_rules.json"), TEXT("\"EFF_DRAW_CARDS\""), TEXT("\"EFF_TEST_PUBLISH_FACT\""), TEXT("handlerId"), TEXT("规则集 effectHandlers 登记测试号"));
	TestJsonMutation(TEXT("Cards/demo_cards.json"), TEXT("\"EFF_DRAW_CARDS\""), TEXT("\"EFF_TEST_PUBLISH_FACT\""), TEXT("handlerId"), TEXT("卡牌效果引用测试号"));
	TestJsonMutation(TEXT("Skills/demo_skills.json"), TEXT("\"EFF_DRAW_CARDS\""), TEXT("\"EFF_TEST_PUBLISH_FACT\""), TEXT("handlerId"), TEXT("技能效果引用测试号"));
	TestJsonMutation(TEXT("Skills/demo_skills.json"), TEXT("\"BeforeStrikeDamage\""), TEXT("\"TIMING_TEST_RESERVED\""), TEXT("listenTiming"), TEXT("技能订阅测试保留时机"));
	TestJsonMutation(TEXT("Seals/Support/demo_support_seals.json"), TEXT("\"EFF_DRAW_CARDS\""), TEXT("\"EFF_TEST_PUBLISH_FACT\""), TEXT("handlerId"), TEXT("辅印追加效果引用测试号"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_27Test, "HeroKill.S28C05.05_27.S21TriggerTimingTerminalConstraintPreserved", HeroKillS28C05BTests::Flags)
bool FHeroKillS28C05_27Test::RunTest(const FString& Parameters)
{
	FHeroKillSkillDefinition ValidDef; ValidDef.SkillId = TEXT("SK_VALID");
	FHeroKillEffectSpec E1; E1.HandlerId = TEXT("EFF_DRAW_CARDS");
	FHeroKillEffectSpec ET; ET.HandlerId = TEXT("EFF_TRIGGER_TIMING");
	ValidDef.Effects = { E1, ET };
	FString Err;
	TestTrue(TEXT("末项 EFF_TRIGGER_TIMING 合法"), FHeroKillSkillCapabilityQuery::ValidateTriggerTimingTerminalConstraint(ValidDef, Err));

	FHeroKillSkillDefinition NonTerminal = ValidDef; NonTerminal.Effects = { ET, E1 };
	TestFalse(TEXT("非末项 EFF_TRIGGER_TIMING 拒绝"), FHeroKillSkillCapabilityQuery::ValidateTriggerTimingTerminalConstraint(NonTerminal, Err));

	FHeroKillSkillDefinition Dup = ValidDef; Dup.Effects = { ET, ET };
	TestFalse(TEXT("重复 EFF_TRIGGER_TIMING 拒绝"), FHeroKillSkillCapabilityQuery::ValidateTriggerTimingTerminalConstraint(Dup, Err));

	// 真实新内核派发合法末项 EFF_TRIGGER_TIMING，并验证同事实二次提交去重不重复执行（M2-R1-08 / 05.27）
	FHKAtomicStartConfig Cfg = HeroKillS28C05BTests::MakeConfigWithDeck(2);
	FHKAtomicSourceBehavior ValidBeh;
	ValidBeh.Registration.OwnerSeat = 0; ValidBeh.Registration.SkillId = TEXT("SK_TERM_OK");
	ValidBeh.Registration.ListenMoment = EHKAtomicMoment::H09; ValidBeh.Registration.bMandatory = true;
	FHKAtomicEffectStep S1; S1.HandlerId = TEXT("EFF_DRAW_CARDS");
	FHKAtomicEffectStep S2; S2.HandlerId = TEXT("EFF_TRIGGER_TIMING");
	ValidBeh.MainEffects = { S1, S2 };
	Cfg.SourceBehaviors = { ValidBeh };

	FHKAtomicKernel K;
	TestTrue(TEXT("合法末项配置新内核开局通过"), K.TryStart(Cfg, Err));
	FHKAtomicFactRecord DmgDraft;
	DmgDraft.BattleId = Cfg.BattleId; DmgDraft.EventId = 77ULL; DmgDraft.FactId = 77ULL; DmgDraft.CommitSeq = 2ULL;
	DmgDraft.Moment = EHKAtomicMoment::H09; DmgDraft.Amount = 1;
	DmgDraft.Participants.OriginalSourceSeat = 0; DmgDraft.Participants.AffectedSeat = 1; DmgDraft.Participants.FinalDamagedSeat = 1;
	TestTrue(TEXT("首次提交事实 77 派发末项技能"), K.SubmitBusinessFact(DmgDraft, Err));
	TestEqual(TEXT("末项 EFF_TRIGGER_TIMING 恰执行 1 次"), K.GetEffectExecCount(TEXT("SK_TERM_OK:Main:1")), 1);
	const int32 TraceBeforeReplay = K.GetTraceLog().Num();
	TestTrue(TEXT("同事实 77 二次提交经持久化机会键去重"), K.SubmitBusinessFact(DmgDraft, Err));
	TestEqual(TEXT("同号重投零压栈及预算轨迹增量"), K.GetTraceLog().Num(), TraceBeforeReplay);
	FHKAtomicFactRecord ChangedDraft = DmgDraft;
	ChangedDraft.Amount = 2;
	TestFalse(TEXT("同号异载荷拒绝"), K.SubmitBusinessFact(ChangedDraft, Err));
	TestEqual(TEXT("冲突重投无轨迹增量"), K.GetTraceLog().Num(), TraceBeforeReplay);
	TestEqual(TEXT("去重后仍保持 1 次不重入"), K.GetEffectExecCount(TEXT("SK_TERM_OK:Main:1")), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C05_28Test, "HeroKill.S28C05.05_28.ManualWaitsVsContinuousInputTraceEquivalent", HeroKillS28C05BTests::Flags)
bool FHeroKillS28C05_28Test::RunTest(const FString& Parameters)
{
	auto RunTrace = [this](bool bExtraAdvanceDuringWait) -> FString
	{
		FHKAtomicStartConfig Cfg = HeroKillS28C05BTests::MakeConfigWithDeck(4);
		FHKAtomicSourceBehavior B1; B1.Registration.OwnerSeat = 0; B1.Registration.SkillId = TEXT("B1");
		B1.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; B1.Registration.ControlledTestKind = 1; B1.bAskConfirm = true;
		FHKAtomicEffectStep P2; P2.HandlerId = TEXT("EFF_TEST_PUBLISH_FACT"); P2.PublishTestKind = 2; B1.MainEffects.Add(P2);
		FHKAtomicSourceBehavior B2; B2.Registration.OwnerSeat = 1; B2.Registration.SkillId = TEXT("B2");
		B2.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; B2.Registration.ControlledTestKind = 2; B2.bAskConfirm = true;
		FHKAtomicEffectStep Noop; Noop.HandlerId = TEXT("EFF_NOOP"); B2.MainEffects.Add(Noop);
		Cfg.SourceBehaviors = { B1, B2 };

		FHKAtomicKernel K; FString Err;
		if (!TestTrue(TEXT("05.28 受控核开局成功"), K.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err)))
		{
			AddError(Err);
			return FString();
		}
		FHKFactParticipants P; P.ActorSeat = 0;
		if (!TestTrue(TEXT("05.28 受控根事实提交成功"), K.TestOnly_SubmitControlledRootFact(1, 0, P, Err)))
		{
			AddError(Err);
			return FString();
		}
		int32 WaitCount = 0;
		while (K.GetOpenRequest().bOpen)
		{
			++WaitCount;
			if (bExtraAdvanceDuringWait) K.Advance();
			const FHKDecisionRequest Req = K.GetOpenRequest();
			if (!TestTrue(FString::Printf(TEXT("05.28 第 %d 次等待应答提交成功"), WaitCount),
				K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::None, true }, Err)))
			{
				AddError(Err);
				return FString();
			}
		}
		TestEqual(TEXT("05.28 必须命中两次真实等待"), WaitCount, 2);
		FString Trace;
		for (const FHKTraceEntry& T : K.GetTraceLog()) Trace += T.ToCanonicalString() + TEXT("\n");
		return Trace;
	};
	TestEqual(TEXT("两次手动等待期间额外 Advance 对照连续提交轨迹完全一致"), RunTrace(true), RunTrace(false));
	return true;
}

#endif
