// 版权与工程归属：HeroKill
// 职责：专项验证 M3 窗口调度深化契约（SpecialDependencies 排序、FreezePackageCandidates 同包不追认、二次实时重验禁扣额度及 SelectTargetCard/强制请求 bAccept 门禁）。
// 依赖：AutomationTest、HKTurnPhaseKernel.h。
// 生命周期边界：纯内存无头测试，不修改旧战斗与 174 项旧测试。

#include "CoreMinimal.h"
#include "Kernel/HKTurnPhaseKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM3HardeningTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FHKTurnKernelStartConfig MakeBaseCfg(uint64 BattleId, int32 Seats = 2)
	{
		FHKTurnKernelStartConfig Cfg;
		Cfg.BattleId = BattleId;
		Cfg.BattleSeed = BattleId;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2;
		Cfg.BaseDrawPerTurn = 1;
		Cfg.Deck.DeckId = TEXT("DECK_M3_HARD");
		Cfg.Deck.Name = TEXT("M3 加固测试牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		Cfg.Deck.ExpectedTotalCount = 16;
		FHeroKillDeckEntry E;
		E.CardId = TEXT("CARD_H");
		E.Suit = EHeroKillCardSuit::Heart;
		FHeroKillCardRank::TryCreatePhysical(6, E.Rank);
		E.Count = 16;
		Cfg.Deck.Entries.Add(E);
		for (int32 s = 0; s < Seats; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s == Seats - 1) ? EHeroKillBattleFaction::Enemy : EHeroKillBattleFaction::Ally;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 4;
			Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM3WindowContractHardeningTest, "HeroKill.M3.Hardening.SpecialDepFreezeRecheckAndAcceptGate", HeroKillM3HardeningTests::Flags)
bool FHeroKillM3WindowContractHardeningTest::RunTest(const FString& Parameters)
{
	// 1. SpecialDependencies 实际驱动窗口执行序：使后席(Seat 1)先于当前回合席(Seat 0)
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3HardeningTests::MakeBaseCfg(3901ULL, 2);
		FHKTurnHookBehavior S0; S0.Registration.OwnerSeat = 0; S0.Registration.SkillId = TEXT("SK_SEAT0_LATER");
		S0.Registration.ListenMoment = EHKAtomicMoment::M08; S0.Registration.bMandatory = true; S0.ActionKind = EHKTurnHookActionKind::SuspendConfirmOnly;

		FHKTurnHookBehavior S1; S1.Registration.OwnerSeat = 1; S1.Registration.SkillId = TEXT("SK_SEAT1_FIRST");
		S1.Registration.ListenMoment = EHKAtomicMoment::M08; S1.Registration.bMandatory = true; S1.ActionKind = EHKTurnHookActionKind::SuspendConfirmOnly;

		Cfg.HookBehaviors = { S0, S1 };
		Cfg.SpecialDependencies = { { TEXT("SK_SEAT1_FIRST"), TEXT("SK_SEAT0_LATER") } };

		FHKTurnPhaseKernel K; FString Err;
		TestTrue(TEXT("专项依赖局开局"), K.TryStart(Cfg, Err));
		const int32 C0 = K.GetZones().GetHandCards(0)[0];
		FHKCardMoveWriteInput In; In.ActorSeat = 0; In.Reason = EHKCardMoveReason::DiscardEffect;
		FHeroKillCardMoveItem Item; Item.EntityCardId = C0; Item.FromLocation = FHeroKillCardLocation::MakeHand(0); Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		In.BatchRequest.Items.Add(Item);
		FHKCardMoveWriteResult Res;
		TestTrue(TEXT("触发 M08"), K.TryCommitMoveBatch(MoveTemp(In), Res, Err));
		if (TestEqual(TEXT("两项按序执行"), K.GetExecutionLog().Num(), 2))
		{
			TestEqual(TEXT("专项依赖使后席先执行"), K.GetExecutionLog()[0], FString(TEXT("Exec:SK_SEAT1_FIRST:Seat1")));
			TestEqual(TEXT("前席后执行"), K.GetExecutionLog()[1], FString(TEXT("Exec:SK_SEAT0_LATER:Seat0")));
		}
	}

	// 2. 确认前禁用触发二次实时重验（零扣额度、零 Exec 日志）+ 同包 FreezePackageCandidates 新来源不追认
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3HardeningTests::MakeBaseCfg(3902ULL, 2);
		FHKTurnHookBehavior Opt; Opt.Registration.OwnerSeat = 0; Opt.Registration.SkillId = TEXT("SK_TWO_POINT_RECHECK");
		Opt.Registration.ListenMoment = EHKAtomicMoment::M08; Opt.Registration.LimitPerTurn = 1;
		Opt.ActionKind = EHKTurnHookActionKind::ExtraDrawCards; Opt.IntParam = 1; Opt.bAskConfirm = true;
		Cfg.HookBehaviors.Add(Opt);

		FHKTurnPhaseKernel K; FString Err;
		TestTrue(TEXT("二次重验局开局"), K.TryStart(Cfg, Err));
		const int32 C0 = K.GetZones().GetHandCards(0)[0];
		FHKCardMoveWriteInput In; In.ActorSeat = 0; In.Reason = EHKCardMoveReason::DiscardEffect;
		FHeroKillCardMoveItem Item; Item.EntityCardId = C0; Item.FromLocation = FHeroKillCardLocation::MakeHand(0); Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		In.BatchRequest.Items.Add(Item);
		FHKCardMoveWriteResult Res;
		TestTrue(TEXT("弃牌弹出确认"), K.TryCommitMoveBatch(MoveTemp(In), Res, Err) && K.HasOpenRequest());

		// 挂起期间：禁用原来源 + 同包中途新注册监听 M06（同包后续投影）的来源 -> 新来源不得追认本包
		const uint64 OptSrcId = K.GetRegistry().GetAllInstances()[0].SourceInstanceId;
		TestTrue(TEXT("挂起期间禁用来源"), K.TestOnly_AddDisableToken(OptSrcId, TEXT("MID_DISABLE"), Err));

		FHKTurnHookBehavior LateHook; LateHook.Registration.OwnerSeat = 0; LateHook.Registration.SkillId = TEXT("SK_LATE_NO_RETRO");
		LateHook.Registration.ListenMoment = EHKAtomicMoment::M06; LateHook.Registration.bMandatory = true;
		LateHook.ActionKind = EHKTurnHookActionKind::SuspendConfirmOnly;
		uint64 LateId = 0ULL;
		TestTrue(TEXT("同包中途新注册监听 M06"), K.TestOnly_RegisterMidMatchSource(LateHook, LateId, Err));

		const FHKDecisionRequest Req = K.GetOpenRequest();
		TestTrue(TEXT("提交确认进入二次重验"), K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, true, 0ULL }, Err));
		TestEqual(TEXT("被禁用来源二次重验跳过：零 Exec 日志"), K.GetExecutionLog().Num(), 0);
		TestEqual(TEXT("被禁用来源零扣额度"), K.GetRegistry().FindInstance(OptSrcId)->UsedThisTurn, 0);
	}

	// 3. SelectTargetCard 与不可放弃强制请求均拒绝 bAccept == false 并保留原请求
	{
		FHKTurnPhaseKernel K; FString Err;
		TestTrue(TEXT("门禁局开局"), K.TryStart(HeroKillM3HardeningTests::MakeBaseCfg(3903ULL, 2), Err));
		TestTrue(TEXT("启动顺次弃牌"), K.TryStartSequentialDiscard(0, 1, 1, Err));
		const FHKDecisionRequest Req = K.GetOpenRequest();
		TestFalse(TEXT("SelectTargetCard 拒绝 bAccept=false"),
			K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, false, Req.Options[0].OpaqueToken }, Err));
		TestTrue(TEXT("拒绝后原选牌请求仍保留"), K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == Req.RequestSeq);
		TestTrue(TEXT("改传 bAccept=true 正常完成"),
			K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, true, Req.Options[0].OpaqueToken }, Err));
		TestEqual(TEXT("正常完成弃牌 1 次"), K.GetSequentialDiscardSuccessCount(), 1);
	}
	return true;
}

#endif
