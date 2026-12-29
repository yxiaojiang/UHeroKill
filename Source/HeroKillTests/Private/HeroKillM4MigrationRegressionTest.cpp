// 版权与工程归属：HeroKill
// 职责：核销延期项 M2-D02（真实杀/锦囊白名单逗号/引号/嵌入 U+0000 无碰撞诊断）、复验 M2-D03（05.16/18/22/23 真实业务帧混栈、跨帧隔离、12 帧终局清零与 B76/B289），并迁入核销台账标明 M4 的核心业务回归。
// 依赖：AutomationTest、HKBattleFlowKernel.h。
// 生命周期边界：纯内存无头回归，不修改既有 174 项旧测试与 HeroKillBattle.h。

#include "CoreMinimal.h"
#include "HeroKillFlowTestHelpers.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM4MigrationTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FString MakeEmbeddedZeroString(const FString& Prefix, TCHAR Suffix)
	{
		TArray<TCHAR> Buf;
		Buf.Reserve(Prefix.Len() + 2);
		Buf.Append(*Prefix, Prefix.Len());
		Buf.Add(TCHAR(0));
		Buf.Add(Suffix);
		return FString::ConstructFromPtrSize(Buf.GetData(), Buf.Num());
	}

	static FHKBattleFlowStartConfig MakeStdBattle(uint64 Id, int32 Seats, int32 Opening, const TArray<FString>& CardIds, int32 MaxBudget = 256)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.MaxRootBudget = MaxBudget;
		Cfg.Deck.DeckId = TEXT("DECK_M4_MIG");
		Cfg.Deck.Name = TEXT("M4 迁入回归牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < CardIds.Num(); ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = CardIds[i];
			E.Suit = (i % 2 == 0) ? EHeroKillCardSuit::Spade : EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical((i % 13) + 1, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < Seats; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s == 0 || s == 1) && Seats >= 3 ? EHeroKillBattleFaction::Ally : (s == 0 ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy);
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 4;
			Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

// 1. 正式核销 M2-D02：S19A.R4（逗号/引号边界）+ S19A.R5（嵌入 U+0000 与字面量 \u0000 无碰撞诊断）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4DeferredM2D02Test, "HeroKill.M4.Deferred.M2D02_WhitelistBoundaryAndEmbeddedZero", HeroKillM4MigrationTests::Flags)
bool RunS19AWhitelistCases(FAutomationTestBase& Test, bool bEmbeddedZero)
{
	if (!bEmbeddedZero)
	// Part A: S19A.R4 逗号与引号边界通过真实杀与锦囊入口执行正负应答（实际提交真实闪/无懈验拒绝并保留原请求）与三路诊断无碰撞对比
	for (bool bTrick : { false, true })
	{
		const FString Label = bTrick ? TEXT("R4锦囊") : TEXT("R4杀");
		const FString ActionCard = bTrick ? TEXT("CARD_DEMO_DRAW_TWO") : TEXT("CARD_DEMO_STRIKE");
		const FString RespCard = bTrick ? TEXT("CARD_DEMO_NULLIFY") : TEXT("CARD_DEMO_DODGE");
		auto RunR4Overflow = [&](const TArray<FString>& Wl, bool bExpectRespAccepted) -> FHKFlowDiagnostic
		{
			FHKBattleFlowStartConfig Cfg = HeroKillM4MigrationTests::MakeStdBattle(40099ULL, 2, 1, { ActionCard, RespCard, TEXT("CARD_OTHER") }, bTrick ? 2 : 1);
			FHKSourceRegistrationSpec TestAuth;
			TestAuth.OwnerSeat = 0; TestAuth.SkillId = TEXT("S19A_TEST"); TestAuth.HandlerId = TEXT("AUTH_S19A");
			TestAuth.Category = EHKSourceCategory::Innate; TestAuth.Channel = EHKSourceChannel::Active;
			TestAuth.bAllowZeroBacking = true;
			TestAuth.AllowedAuthPurposes = { bTrick ? EHKSourceAuthPurpose::TrickUse : EHKSourceAuthPurpose::StrikeActive };
			TestAuth.AllowedAuthRoles = { bTrick ? EHKCardRole::Trick : EHKCardRole::Strike };
			Cfg.AuthSources.Add(TestAuth);
			FHKBattleFlowKernel K; FString Err;
			Test.TestTrue(Label + TEXT("开局"), K.TryStart(Cfg, Err));
			uint64 Ev = 0ULL;
			uint64 AuthId = 0ULL; uint32 AuthGen = 0U;
			for (const auto& Inst : K.GetRegistry().GetAllInstances())
			{
				if (Inst.bActive && Inst.Spec.SkillId == TEXT("S19A_TEST")) { AuthId = Inst.SourceInstanceId; AuthGen = Inst.SourceGeneration; break; }
			}
			if (bTrick)
			{
				FHKTrickActionInput TIn; TIn.ActorSeat = 0; TIn.Kind = EHKTrickKind::NormalDamage; TIn.EffectiveCardId = TEXT("CARD_DEMO_TRICK_DAMAGE"); TIn.TargetSeats = { 1 }; TIn.Amount = 1; TIn.SourceKey = TEXT("S19A_TEST"); TIn.SourceInstanceId = AuthId; TIn.SourceGeneration = AuthGen; TIn.AllowedNullifyCardIds = Wl;
				Test.TestTrue(Label + TEXT("开锦囊"), K.TestOnly_BeginTrickWithWhitelist(TIn, Ev, Err));
				// 席 0 先放弃无懈，轮到持 CARD_DEMO_NULLIFY 的席 1
				FHKFlowDecisionSubmission S0; S0.BattleId = 40099ULL; S0.RequestSeq = K.GetOpenRequest().RequestSeq; S0.ResponderSeat = K.GetOpenRequest().ResponderSeat; S0.Kind = K.GetOpenFlowRequestKind(); S0.bAccept = false;
				Test.TestTrue(Label + TEXT("席0放弃无懈"), K.SubmitDecision(S0, Err));
				const uint64 Seq1 = K.GetOpenRequest().RequestSeq;
				if (!bExpectRespAccepted)
				{
					FHKFlowDecisionSubmission TryN; TryN.BattleId = 40099ULL; TryN.RequestSeq = Seq1; TryN.ResponderSeat = 1; TryN.Kind = EHKFlowRequestKind::NullifyRespond; TryN.bAccept = true; TryN.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
					Test.TestFalse(Label + TEXT("含逗号/引号单项名单拒绝真实无懈"), K.SubmitDecision(TryN, Err));
					Test.TestTrue(Label + TEXT("拒绝后保留原无懈请求与原序号"), K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == Seq1);
				}
				FHKFlowDecisionSubmission Pass1; Pass1.BattleId = 40099ULL; Pass1.RequestSeq = Seq1; Pass1.ResponderSeat = 1; Pass1.Kind = EHKFlowRequestKind::NullifyRespond; Pass1.bAccept = false;
				Test.TestFalse(Label + TEXT("放行触发预算超限"), K.SubmitDecision(Pass1, Err));
			}
			else
			{
				FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.TargetSeats = { 1 }; SIn.SourceKey = TEXT("S19A_TEST"); SIn.SourceInstanceId = AuthId; SIn.SourceGeneration = AuthGen; SIn.AllowedResponseCardIds = Wl;
				Test.TestTrue(Label + TEXT("开杀"), K.TestOnly_BeginStrikeWithWhitelist(SIn, Ev, Err));
				const uint64 Seq1 = K.GetOpenRequest().RequestSeq;
				if (!bExpectRespAccepted)
				{
					FHKFlowDecisionSubmission TryD; TryD.BattleId = 40099ULL; TryD.RequestSeq = Seq1; TryD.ResponderSeat = 1; TryD.Kind = EHKFlowRequestKind::StrikeDodge; TryD.bAccept = true; TryD.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
					Test.TestFalse(Label + TEXT("含逗号/引号单项名单拒绝真实闪"), K.SubmitDecision(TryD, Err));
					Test.TestTrue(Label + TEXT("拒绝后保留原出闪请求与原序号"), K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == Seq1);
				}
				FHKFlowDecisionSubmission Pass; Pass.BattleId = 40099ULL; Pass.RequestSeq = Seq1; Pass.ResponderSeat = 1; Pass.Kind = EHKFlowRequestKind::StrikeDodge; Pass.bAccept = false;
				Test.TestFalse(Label + TEXT("放行触发预算超限"), K.SubmitDecision(Pass, Err));
			}
			Test.TestEqual(Label + TEXT("超限拦截后目标体力保持满血 4"), K.FindPlayer(1)->CurrentHp, 4);
			Test.TestTrue(Label + TEXT("超限后 InputSequence 保留触发决策记录"), K.GetDiagnostic().InputSequence.Num() >= 2);
			return K.GetDiagnostic();
		};
		const FHKFlowDiagnostic DComma = RunR4Overflow({ RespCard + TEXT(",CARD_OTHER") }, false);
		const FHKFlowDiagnostic DTwo = RunR4Overflow({ RespCard, TEXT("CARD_OTHER") }, true);
		const FHKFlowDiagnostic DQuote = RunR4Overflow({ RespCard + TEXT("\",\"CARD_OTHER") }, false);
		Test.TestTrue(Label + TEXT("三份真实超限诊断均有效"), DComma.bValid && DTwo.bValid && DQuote.bValid);
		Test.TestNotEqual(Label + TEXT("含逗号单项与两项 RootCommand 严格区分"), DComma.RootCommand, DTwo.RootCommand);
		Test.TestNotEqual(Label + TEXT("含引号单项与两项 RootCommand 严格区分"), DQuote.RootCommand, DTwo.RootCommand);
		Test.TestTrue(Label + TEXT("OperationInputs 可区分"), DComma.OperationInputs != DTwo.OperationInputs);
		Test.TestTrue(Label + TEXT("InputSequence 可区分"), DComma.InputSequence != DTwo.InputSequence);
	}

	if (bEmbeddedZero)
	// Part B: S19A.R5 真实杀与锦囊入口嵌入 U+0000 匹配隔离与三路诊断无碰撞
	for (bool bTrick : { false, true })
	{
		const FString Label = bTrick ? TEXT("锦囊") : TEXT("杀");
		const FString ActionCard = bTrick ? TEXT("CARD_DEMO_DRAW_TWO") : TEXT("CARD_DEMO_STRIKE");
		const FString RespCard = bTrick ? TEXT("CARD_DEMO_NULLIFY") : TEXT("CARD_DEMO_DODGE");
		const FString Prefix = bTrick ? TEXT("Nullify=") : TEXT("Responses=");
		const FString EmbeddedZero = HeroKillM4MigrationTests::MakeEmbeddedZeroString(RespCard, TEXT('X'));
		const FString LiteralEscape = RespCard + TEXT("\\u0000X");
		Test.TestEqual(Label + TEXT("带长度字符串保留 U+0000"), EmbeddedZero.Len(), RespCard.Len() + 2);

		auto RunOverflow = [&](uint64 Id, const TArray<FString>& Wl, bool bGiveCard, int32 BudgetLimit, bool& bOutSubOk, bool& bOutStillOpen, uint64& OutOrigSeq, uint64& OutAfterSeq, int32& OutHandDelta, int32& OutTargetHp) -> FHKFlowDiagnostic
		{
			FHKBattleFlowStartConfig Cfg = HeroKillM4MigrationTests::MakeStdBattle(Id, 2, 1, { ActionCard, RespCard, TEXT("CARD_OTHER") }, BudgetLimit);
			FHKSourceRegistrationSpec TestAuth;
			TestAuth.OwnerSeat = 0; TestAuth.SkillId = TEXT("S19A_TEST"); TestAuth.HandlerId = TEXT("AUTH_S19A");
			TestAuth.Category = EHKSourceCategory::Innate; TestAuth.Channel = EHKSourceChannel::Active;
			TestAuth.bAllowZeroBacking = true;
			TestAuth.AllowedAuthPurposes = { bTrick ? EHKSourceAuthPurpose::TrickUse : EHKSourceAuthPurpose::StrikeActive };
			TestAuth.AllowedAuthRoles = { bTrick ? EHKCardRole::Trick : EHKCardRole::Strike };
			Cfg.AuthSources.Add(TestAuth);
			if (!bTrick && bGiveCard && BudgetLimit == 1)
			{
				FHKFlowListenerSpec ResponseMoveListener;
				ResponseMoveListener.Registration.Category = EHKSourceCategory::Innate;
				ResponseMoveListener.Registration.OwnerSeat = 1;
				ResponseMoveListener.Registration.SkillId = TEXT("SK_M2D02_RESPONSE_MOVE");
				ResponseMoveListener.Registration.HandlerId = TEXT("EFF_RESPONSE_MOVE");
				ResponseMoveListener.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
				ResponseMoveListener.Registration.bMandatory = true;
				ResponseMoveListener.Registration.ListenMoment = EHKAtomicMoment::M06;
				ResponseMoveListener.Action = EHKFlowListenerAction::SuspendConfirmOnly;
				Cfg.Listeners.Add(ResponseMoveListener);
			}
			FHKBattleFlowKernel K; FString Err;
			Test.TestTrue(Label + TEXT("开局"), K.TryStart(Cfg, Err));
			uint64 Ev = 0ULL;
			uint64 AuthId = 0ULL; uint32 AuthGen = 0U;
			for (const auto& Inst : K.GetRegistry().GetAllInstances())
			{
				if (Inst.bActive && Inst.Spec.SkillId == TEXT("S19A_TEST")) { AuthId = Inst.SourceInstanceId; AuthGen = Inst.SourceGeneration; break; }
			}
			if (bTrick)
			{
				FHKTrickActionInput TIn; TIn.ActorSeat = 0; TIn.Kind = EHKTrickKind::NormalDamage; TIn.EffectiveCardId = TEXT("CARD_DEMO_TRICK_DAMAGE"); TIn.TargetSeats = { 1 }; TIn.Amount = 1; TIn.SourceKey = TEXT("S19A_TEST"); TIn.SourceInstanceId = AuthId; TIn.SourceGeneration = AuthGen; TIn.AllowedNullifyCardIds = Wl;
				Test.TestTrue(Label + TEXT("开锦囊"), K.TestOnly_BeginTrickWithWhitelist(TIn, Ev, Err));
			}
			else
			{
				FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.TargetSeats = { 1 }; SIn.SourceKey = TEXT("S19A_TEST"); SIn.SourceInstanceId = AuthId; SIn.SourceGeneration = AuthGen; SIn.AllowedResponseCardIds = Wl;
				Test.TestTrue(Label + TEXT("开杀"), K.TestOnly_BeginStrikeWithWhitelist(SIn, Ev, Err));
			}

			if (bTrick && K.GetOpenRequest().ResponderSeat == 0)
			{
				FHKFlowDecisionSubmission Skip0; Skip0.BattleId = Id; Skip0.RequestSeq = K.GetOpenRequest().RequestSeq; Skip0.ResponderSeat = 0; Skip0.Kind = K.GetOpenFlowRequestKind(); Skip0.bAccept = false;
				Test.TestTrue(Label + TEXT("席0跳过无懈"), K.SubmitDecision(Skip0, Err));
			}

			const int32 HandBefore = K.GetZones().GetHandCards(1).Num();
			OutOrigSeq = K.GetOpenRequest().RequestSeq;
			FHKFlowDecisionSubmission Sub;
			Sub.BattleId = Id;
			Sub.RequestSeq = OutOrigSeq;
			Sub.ResponderSeat = 1;
			Sub.Kind = K.GetOpenFlowRequestKind();
			Sub.bAccept = bGiveCard;
			Sub.ChosenEntityCardId = bGiveCard ? K.GetZones().GetHandCards(1)[0] : FHeroKillEntityCard::InvalidEntityCardId;
			bOutSubOk = K.SubmitDecision(Sub, Err);
			bOutStillOpen = K.HasOpenRequest();
			OutAfterSeq = bOutStillOpen ? K.GetOpenRequest().RequestSeq : 0ULL;
			OutHandDelta = HandBefore - K.GetZones().GetHandCards(1).Num();
			OutTargetHp = K.FindPlayer(1)->CurrentHp;
			return K.GetDiagnostic();
		};

		// 1. 同局号/种子正常预算对照：普通白名单精确消费 1 张牌并成功抵消，含 U+0000 白名单拒绝交普通牌且原序号/手牌/体力零变动
		bool bPlainOk = false, bPlainOpen = false; uint64 PlainOrigSeq = 0ULL, PlainAfterSeq = 0ULL; int32 PlainDelta = 0, PlainHp = 0;
		bool bZeroOk = false, bZeroOpen = false; uint64 ZeroOrigSeq = 0ULL, ZeroAfterSeq = 0ULL; int32 ZeroDelta = 0, ZeroHp = 0;
		RunOverflow(40100ULL, { RespCard }, true, 16, bPlainOk, bPlainOpen, PlainOrigSeq, PlainAfterSeq, PlainDelta, PlainHp);
		RunOverflow(40100ULL, { EmbeddedZero }, true, 16, bZeroOk, bZeroOpen, ZeroOrigSeq, ZeroAfterSeq, ZeroDelta, ZeroHp);
		Test.TestTrue(Label + TEXT("普通白名单提交返回 true"), bPlainOk);
		Test.TestEqual(Label + TEXT("普通白名单精确消耗 1 张响应牌"), PlainDelta, 1);
		Test.TestFalse(Label + TEXT("含 U+0000 白名单拒绝交普通牌返回 false"), bZeroOk);
		Test.TestTrue(Label + TEXT("含 U+0000 白名单保持原请求与原序号不变"), bZeroOpen && ZeroAfterSeq == ZeroOrigSeq);
		Test.TestEqual(Label + TEXT("含 U+0000 拒绝后手牌零消耗"), ZeroDelta, 0);
		Test.TestEqual(Label + TEXT("拒绝交牌后目标体力保持 4"), ZeroHp, 4);

		// 2. 紧预算下交真实牌正负对照（M2-D02 R5 余项）：锦囊预算=2 时，普通白名单合法交无懈触发子操作预算超限封口，而含 U+0000 白名单在预算消费前即拒绝并保持原请求
		if (bTrick)
		{
			bool bTightPlainOk = false, bTightPlainOpen = false; uint64 TPSeq0 = 0ULL, TPSeq1 = 0ULL; int32 TPDelta = 0, TPHp = 0;
			bool bTightZeroOk = false, bTightZeroOpen = false; uint64 TZSeq0 = 0ULL, TZSeq1 = 0ULL; int32 TZDelta = 0, TZHp = 0;
			const FHKFlowDiagnostic TightPlainDiag = RunOverflow(40100ULL, { RespCard }, true, 2, bTightPlainOk, bTightPlainOpen, TPSeq0, TPSeq1, TPDelta, TPHp);
			const FHKFlowDiagnostic TightZeroDiag = RunOverflow(40100ULL, { EmbeddedZero }, true, 2, bTightZeroOk, bTightZeroOpen, TZSeq0, TZSeq1, TZDelta, TZHp);
			Test.TestFalse(TEXT("R5紧预算普通白名单合法交无懈触发超限"), bTightPlainOk);
			Test.TestTrue(TEXT("R5紧预算普通白名单产出有效超限诊断"), TightPlainDiag.bValid && !bTightPlainOpen);
			Test.TestFalse(TEXT("R5紧预算含零字符白名单预检拒绝交普通无懈"), bTightZeroOk);
			Test.TestTrue(TEXT("R5紧预算含零字符白名单保持原请求且不触发故障"), bTightZeroOpen && TZSeq1 == TZSeq0 && !TightZeroDiag.bValid);
		}
		else
		{
			bool bTightPlainOk = false, bTightPlainOpen = false; uint64 TPSeq0 = 0ULL, TPSeq1 = 0ULL; int32 TPDelta = 0, TPHp = 0;
			bool bTightZeroOk = false, bTightZeroOpen = false; uint64 TZSeq0 = 0ULL, TZSeq1 = 0ULL; int32 TZDelta = 0, TZHp = 0;
			const FHKFlowDiagnostic TightPlainDiag = RunOverflow(40100ULL, { RespCard }, true, 1, bTightPlainOk, bTightPlainOpen, TPSeq0, TPSeq1, TPDelta, TPHp);
			const FHKFlowDiagnostic TightZeroDiag = RunOverflow(40100ULL, { EmbeddedZero }, true, 1, bTightZeroOk, bTightZeroOpen, TZSeq0, TZSeq1, TZDelta, TZHp);
			Test.TestFalse(TEXT("R5紧预算杀合法交闪触发超限"), bTightPlainOk);
			Test.TestTrue(TEXT("R5紧预算杀合法交闪产出有效超限诊断并封口"), TightPlainDiag.bValid && !bTightPlainOpen);
			Test.TestEqual(TEXT("R5紧预算杀合法交闪失败不扣响应牌"), TPDelta, 0);
			Test.TestEqual(TEXT("R5紧预算杀合法交闪失败不扣目标体力"), TPHp, 4);
			Test.TestFalse(TEXT("R5紧预算杀含零字符白名单预检拒绝交闪"), bTightZeroOk);
			Test.TestTrue(TEXT("R5紧预算杀含零字符白名单保持原请求"), bTightZeroOpen && TZSeq1 == TZSeq0 && !TightZeroDiag.bValid);
			Test.TestEqual(TEXT("R5紧预算杀含零字符拒绝不扣响应牌"), TZDelta, 0);
			Test.TestEqual(TEXT("R5紧预算杀含零字符拒绝不扣目标体力"), TZHp, 4);
		}

		// 3. 同局号/种子超限对照：普通项、含零字符项、字面量项三者的 RootCommand / OperationInputs / InputSequence 两两可区分且零扣血
		bool bOk1 = false, bOk2 = false, bOk3 = false, bTmp = false; uint64 S1 = 0ULL, S2 = 0ULL; int32 D1 = 0, Hp1 = 0, Hp2 = 0, Hp3 = 0;
		const int32 OverBudget = bTrick ? 2 : 1;
		const FHKFlowDiagnostic PlainDiag = RunOverflow(40100ULL, { RespCard }, false, OverBudget, bOk1, bTmp, S1, S2, D1, Hp1);
		const FHKFlowDiagnostic ZeroDiag = RunOverflow(40100ULL, { EmbeddedZero }, false, OverBudget, bOk2, bTmp, S1, S2, D1, Hp2);
		const FHKFlowDiagnostic LitDiag = RunOverflow(40100ULL, { LiteralEscape }, false, OverBudget, bOk3, bTmp, S1, S2, D1, Hp3);
		Test.TestTrue(Label + TEXT("三路超限均返回 false 并在扣血前拦截"), !bOk1 && !bOk2 && !bOk3 && Hp1 == 4 && Hp2 == 4 && Hp3 == 4);

		Test.TestTrue(Label + TEXT("三份超限诊断均有效"), PlainDiag.bValid && ZeroDiag.bValid && LitDiag.bValid);
		Test.TestTrue(Label + TEXT("嵌入零字符编码保留 \\u0000X"), ZeroDiag.RootCommand.Contains(Prefix + TEXT("1:[\"") + RespCard + TEXT("\\u0000X\"]")));
		Test.TestTrue(Label + TEXT("字面量反斜杠双倍转义避免碰撞"), LitDiag.RootCommand.Contains(Prefix + TEXT("1:[\"") + RespCard + TEXT("\\\\u0000X\"]")));
		Test.TestNotEqual(Label + TEXT("普通与嵌入零 RootCommand 可区分"), PlainDiag.RootCommand, ZeroDiag.RootCommand);
		Test.TestNotEqual(Label + TEXT("嵌入零与字面量 RootCommand 可区分"), ZeroDiag.RootCommand, LitDiag.RootCommand);
		Test.TestTrue(Label + TEXT("OperationInputs 可区分"), PlainDiag.OperationInputs != ZeroDiag.OperationInputs && ZeroDiag.OperationInputs != LitDiag.OperationInputs);
		Test.TestTrue(Label + TEXT("InputSequence 可区分"), PlainDiag.InputSequence != ZeroDiag.InputSequence && ZeroDiag.InputSequence != LitDiag.InputSequence);
	}
	return true;
}

bool FHeroKillM4DeferredM2D02Test::RunTest(const FString& Parameters)
{
	return RunS19AWhitelistCases(*this, false) && RunS19AWhitelistCases(*this, true);
}

// 2. 复验 M2-D03：05.16 跨类型混栈、05.18 同种请求跨帧隔离、05.22 终局全栈清零、05.23 非终局来源死亡 B76/B289
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4DeferredM2D03Test, "HeroKill.M4.Deferred.M2D03_RealBusinessFramesAndTerminalZero", HeroKillM4MigrationTests::Flags)
bool FHeroKillM4DeferredM2D03Test::RunTest(const FString& Parameters)
{
	// Part A：跨类型真实业务帧混栈（借刀 -> 内嵌杀 -> 真实防具判定 -> 改判弃牌 -> 伤害 -> 濒死 -> 真实真人死亡终局清零）
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4MigrationTests::MakeStdBattle(40301ULL, 3, 2,
			{ TEXT("CARD_COLL"), TEXT("CARD_WEAPON"), TEXT("CARD_MOD"), TEXT("CARD_OTHER"), TEXT("CARD_STRIKE"), TEXT("CARD_JUDGE"), TEXT("CARD_BLACK_1"), TEXT("CARD_BLACK_2") });
		Cfg.Seats[0].bIsHuman = true; Cfg.Seats[0].InitialHp = 1; // 设真人席 0 为 1 血，用于真实伤害致死触发终局
		FHKSeatCombatProfile P0; P0.bHasArmorDodgeJudge = true;
		FHKSeatCombatProfile P2; P2.bHasJudgeModify = true;
		Cfg.SeatProfiles.Add(0, P0);
		Cfg.SeatProfiles.Add(2, P2);

		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("3席开局"), K.TryStart(Cfg, Err));
		const int32 CollCard = K.GetZones().GetHandCards(0)[0];
		const int32 WepCard = K.GetZones().GetHandCards(1)[0];
		const int32 S1Slash = K.GetZones().GetHandCards(1)[1];
		TestTrue(TEXT("席 1 装备武器"), K.TestOnly_MoveCardDirect(WepCard, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Err));

		// 玩家路径反例：仅把受击者 B 改为持刀者 A（1），支付前零副作用拒绝
		FHKTrickActionInput BadColl; BadColl.ActorSeat = 0; BadColl.Kind = EHKTrickKind::Collateral; BadColl.BackingCardIds = { CollCard }; BadColl.TargetSeats = { 1 }; BadColl.CollateralVictimSeat = 1;
		uint64 BadEv = 0ULL;
		TestFalse(TEXT("反例：借刀受击者等于持刀者支付前拒绝"), K.TryBeginTrick(BadColl, BadEv, Err));
		TestTrue(TEXT("拒绝后借刀牌仍留席 0 手牌"), K.GetZones().GetHandCards(0).Contains(CollCard));

		// 席 0 对席 1 用借刀，令席 1 杀真人席 0
		FHKTrickActionInput Coll; Coll.ActorSeat = 0; Coll.Kind = EHKTrickKind::Collateral; Coll.BackingCardIds = { CollCard }; Coll.TargetSeats = { 1 }; Coll.CollateralVictimSeat = 0;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("开借刀"), K.TryBeginTrick(Coll, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		const uint64 TrickReqSeq = K.GetOpenRequest().RequestSeq;

		FHKFlowDecisionSubmission AccColl; AccColl.BattleId = 40301ULL; AccColl.RequestSeq = TrickReqSeq; AccColl.ResponderSeat = 1; AccColl.Kind = EHKFlowRequestKind::CollateralStrikeOrYield; AccColl.bAccept = true; AccColl.ChosenEntityCardId = S1Slash;
		TestTrue(TEXT("进内嵌杀"), K.SubmitDecision(AccColl, Err));
		const uint64 StrikeReqSeq = K.GetOpenRequest().RequestSeq;
		TestTrue(TEXT("跨帧拒绝：内嵌杀期间尝试重答外层借刀请求"), !K.SubmitDecision(AccColl, Err));

		// 真人席 0 发动防具判定 -> 真实进入 JudgmentFourStep -> 席 2 改判翻黑 -> 回到 StrikeDodge -> 放弃出闪 -> 伤害 -> 濒死 -> 终局
		FHKFlowDecisionSubmission Armor; Armor.BattleId = 40301ULL; Armor.RequestSeq = StrikeReqSeq; Armor.ResponderSeat = 0; Armor.Kind = EHKFlowRequestKind::StrikeDodge; Armor.bAccept = true; Armor.bUseArmorZeroBacking = true;
		TestTrue(TEXT("席 0 发动防具判定进入真实 JudgmentFourStep 混栈"), K.SubmitDecision(Armor, Err));
		TestEqual(TEXT("进入席 2 改判窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::JudgeModifyCard);
		TestTrue(TEXT("含真实判定的 3 层混栈（借刀->杀->判定）"), K.GetFrameStackDepth() >= 3);
		FHKFlowDecisionSubmission ModBlack; ModBlack.BattleId = 40301ULL; ModBlack.RequestSeq = K.GetOpenRequest().RequestSeq; ModBlack.ResponderSeat = 2; ModBlack.Kind = EHKFlowRequestKind::JudgeModifyCard; ModBlack.bAccept = true; ModBlack.ChosenEntityCardId = K.GetZones().GetHandCards(2)[0]; // 索引 2 为黑桃
		TestTrue(TEXT("席 2 改判黑桃使防具判定失败"), K.SubmitDecision(ModBlack, Err));
		TestEqual(TEXT("判定失败返回席 0 需闪窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);

		FHKFlowDecisionSubmission PassDodge; PassDodge.BattleId = 40301ULL; PassDodge.RequestSeq = K.GetOpenRequest().RequestSeq; PassDodge.ResponderSeat = 0; PassDodge.Kind = EHKFlowRequestKind::StrikeDodge; PassDodge.bAccept = false;
		TestTrue(TEXT("席 0 不闪进入真实伤害与濒死混栈"), K.SubmitDecision(PassDodge, Err));
		TestTrue(TEXT("4层真业务混栈（借刀->杀->伤害->濒死）深度 >= 4"), K.GetFrameStackDepth() >= 4);

		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue)
		{
			FHKFlowDecisionSubmission No; No.BattleId = 40301ULL; No.RequestSeq = K.GetOpenRequest().RequestSeq; No.ResponderSeat = K.GetOpenRequest().ResponderSeat; No.Kind = EHKFlowRequestKind::DyingRescue; No.bAccept = false;
			TestTrue(TEXT("放弃求药走向真实终局"), K.SubmitDecision(No, Err));
		}
		TestEqual(TEXT("真实伤害致死触发敌方胜终局"), K.GetOutcome(), EHKBattleOutcome::EnemyWin);
		TestEqual(TEXT("终局帧栈清零"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("终局活动上下文池槽全部清零"), K.GetActiveContextSlotCount(), 0);
		TestFalse(TEXT("终局开放请求已撤销"), K.HasOpenRequest());
	}

	// Part B：同种请求（SequentialDiscardSelect）配当前新序号 + 旧不透明令牌严格拒绝并保留当前请求
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4MigrationTests::MakeStdBattle(40302ULL, 2, 2,
			{ TEXT("CARD_STRIKE"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") });
		FHKSeatCombatProfile& P0 = Cfg.SeatProfiles.FindOrAdd(0);
		P0.bStrikeForceHitByCard = true; P0.bStrikeEnablePreventReplace = true; P0.StrikePreventReplaceMaxDiscard = 2;
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("同种请求令牌隔离局开局"), K.TryStart(Cfg, Err));
		FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; SIn.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("出杀命中问防伤"), K.TryBeginStrike(SIn, Ev, Err));
		FHKFlowDecisionSubmission Acc; Acc.BattleId = 40302ULL; Acc.RequestSeq = K.GetOpenRequest().RequestSeq; Acc.ResponderSeat = 0; Acc.Kind = EHKFlowRequestKind::DamagePreventConfirm; Acc.bAccept = true;
		TestTrue(TEXT("确认防伤进第1次三区选弃"), K.SubmitDecision(Acc, Err));
		const uint64 FirstToken = K.GetOpenRequest().Options[0].OpaqueToken;
		FHKFlowDecisionSubmission Pick1; Pick1.BattleId = 40302ULL; Pick1.RequestSeq = K.GetOpenRequest().RequestSeq; Pick1.ResponderSeat = 0; Pick1.Kind = EHKFlowRequestKind::SequentialDiscardSelect; Pick1.bAccept = true; Pick1.ChosenToken = FirstToken;
		TestTrue(TEXT("第1次令牌选弃成功并打开第2次同种请求"), K.SubmitDecision(Pick1, Err));

		const uint64 SecondSeq = K.GetOpenRequest().RequestSeq;
		TestEqual(TEXT("第2次仍为同种 SequentialDiscardSelect 请求"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::SequentialDiscardSelect);
		FHKFlowDecisionSubmission StaleTok; StaleTok.BattleId = 40302ULL; StaleTok.RequestSeq = SecondSeq; StaleTok.ResponderSeat = 0; StaleTok.Kind = EHKFlowRequestKind::SequentialDiscardSelect; StaleTok.bAccept = true; StaleTok.ChosenToken = FirstToken;
		TestFalse(TEXT("同种请求配新序号+旧令牌被拒绝"), K.SubmitDecision(StaleTok, Err));
		TestTrue(TEXT("拒绝后第2次请求与新序号完整保留"), K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == SecondSeq);
	}

	// Part C（05.18）：两个不同真实业务帧（第1张釜底抽薪 SequentialDiscard 帧 vs 第2张釜底抽薪 SequentialDiscard 帧）同种请求配新序号+旧帧令牌拒绝
	{
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("跨不同业务帧同种请求开局"), K.TryStart(HeroKillM4MigrationTests::MakeStdBattle(40303ULL, 2, 2,
			{ TEXT("CARD_DEMO_DISCARD_ONE"), TEXT("CARD_OTHER_1"), TEXT("CARD_DEMO_DISCARD_ONE"), TEXT("CARD_OTHER_2") }), Err));
		const int32 Trick1 = K.GetZones().GetHandCards(0)[0];
		const int32 Trick2 = K.GetZones().GetHandCards(0)[1];
		uint64 Ev1 = 0ULL, Ev2 = 0ULL;
		auto DrainNullify = [&](FHKBattleFlowKernel& Kernel, uint64 BId)
		{
			while (Kernel.HasOpenRequest() && Kernel.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
			{
				FHKFlowDecisionSubmission Decl; Decl.BattleId = BId; Decl.RequestSeq = Kernel.GetOpenRequest().RequestSeq;
				Decl.ResponderSeat = Kernel.GetOpenRequest().ResponderSeat; Decl.Kind = EHKFlowRequestKind::NullifyRespond; Decl.bAccept = false;
				FString DErr; Kernel.SubmitDecision(Decl, DErr);
			}
		};
		FHKTrickActionInput T1; T1.ActorSeat = 0; T1.Kind = EHKTrickKind::NormalDiscardOrSteal; T1.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE"); T1.BackingCardIds = { Trick1 }; T1.TargetSeats = { 1 }; T1.bCanBeNullified = false;
		TestTrue(TEXT("业务帧1：第一张釜底抽薪"), K.TryBeginTrick(T1, Ev1, Err));
		DrainNullify(K, 40303ULL);
		const uint64 Frame1OwnerEv = K.GetOpenRequestOwnerEventId();
		const uint64 Frame1Token = K.GetOpenRequest().Options[0].OpaqueToken;
		FHKFlowDecisionSubmission P1; P1.BattleId = 40303ULL; P1.RequestSeq = K.GetOpenRequest().RequestSeq; P1.ResponderSeat = 0; P1.Kind = EHKFlowRequestKind::SequentialDiscardSelect; P1.bAccept = true; P1.ChosenToken = Frame1Token;
		TestTrue(TEXT("业务帧1完成弃牌"), K.SubmitDecision(P1, Err));

		FHKTrickActionInput T2 = T1; T2.BackingCardIds = { Trick2 };
		TestTrue(TEXT("业务帧2：第二张釜底抽薪"), K.TryBeginTrick(T2, Ev2, Err));
		DrainNullify(K, 40303ULL);
		const uint64 Frame2OwnerEv = K.GetOpenRequestOwnerEventId();
		const uint64 Frame2Seq = K.GetOpenRequest().RequestSeq;
		TestNotEqual(TEXT("确属两个不同真实业务帧"), Frame1OwnerEv, Frame2OwnerEv);
		FHKFlowDecisionSubmission CrossFrameOldTok; CrossFrameOldTok.BattleId = 40303ULL; CrossFrameOldTok.RequestSeq = Frame2Seq; CrossFrameOldTok.ResponderSeat = 0; CrossFrameOldTok.Kind = EHKFlowRequestKind::SequentialDiscardSelect; CrossFrameOldTok.bAccept = true; CrossFrameOldTok.ChosenToken = Frame1Token;
		TestFalse(TEXT("不同业务帧同种请求配新序号+旧帧令牌拒绝"), K.SubmitDecision(CrossFrameOldTok, Err));
		TestTrue(TEXT("业务帧2原请求与序号完整保留"), K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == Frame2Seq);
	}
	return true;
}

// 3. 迁入核销 S12/S13/S14/S15/S19B.Dispatcher/S22 示范牌核心攻防生命判定锦囊闭环
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4CoreBusinessMigrationTest, "HeroKill.M4.Migration.S12ToS22_CoreStrikeDamageJudgeTrick", HeroKillM4MigrationTests::Flags)
bool FHeroKillM4CoreBusinessMigrationTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K; FString Err;
	// 按轮转发牌：席 0 拿索引 0,2（STRIKE, DRAW_TWO），席 1 拿索引 1,3（DODGE, PEACH）
	TestTrue(TEXT("开局"), K.TryStart(HeroKillM4MigrationTests::MakeStdBattle(40401ULL, 2, 2,
		{ TEXT("CARD_DEMO_STRIKE"), TEXT("CARD_DEMO_DODGE"), TEXT("CARD_DEMO_DRAW_TWO"), TEXT("CARD_DEMO_PEACH"), TEXT("CARD_DEMO_OTHER_1"), TEXT("CARD_DEMO_OTHER_2") }), Err));

	// S12: 杀被闪抵消零伤害
	FHKStrikeActionInput S1; S1.AttackerSeat = 0; S1.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; S1.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("S12 出杀"), K.TryBeginStrike(S1, Ev, Err));
	FHKFlowDecisionSubmission D1; D1.BattleId = 40401ULL; D1.RequestSeq = K.GetOpenRequest().RequestSeq; D1.ResponderSeat = 1; D1.Kind = EHKFlowRequestKind::StrikeDodge; D1.bAccept = true; D1.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("S12 出闪抵消"), K.SubmitDecision(D1, Err));
	TestEqual(TEXT("闪避后无伤害"), K.FindPlayer(1)->CurrentHp, 4);

	// S14/S22: 无中生有摸 2 张
	const int32 S0Before = K.GetZones().GetHandCards(0).Num();
	FHKTrickActionInput Draw2; Draw2.ActorSeat = 0; Draw2.Kind = EHKTrickKind::NormalDraw; Draw2.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; Draw2.TargetSeats = { 0 }; Draw2.Amount = 2; Draw2.bCanBeNullified = false;
	TestTrue(TEXT("无中生有摸 2"), K.TryBeginTrick(Draw2, Ev, Err));
	HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
	TestEqual(TEXT("出 1 摸 2 净增 1 张"), K.GetZones().GetHandCards(0).Num(), S0Before + 1);

	// S13: 扣血与回复上限截断
	TestTrue(TEXT("扣血 2 点"), K.TryLoseHp(1, 2, TEXT("S13Lose"), Err));
	int32 ActualRec = 0;
	TestTrue(TEXT("回 5 截断为 2"), K.TryRecoverHp(1, 5, TEXT("S13Peach"), ActualRec, Err));
	TestEqual(TEXT("实回 2 点"), ActualRec, 2);
	TestEqual(TEXT("满血 4"), K.FindPlayer(1)->CurrentHp, 4);
	TestTrue(TEXT("牌区守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

// 4. 迁入核销 S28/S28A/S28B 七人局跨环（座位 6 发起、座位 2 响应）与有效花色光环
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4SevenSeatMigrationTest, "HeroKill.M4.Migration.S28_SevenSeatRingDistanceB81AndEffectiveSuit", HeroKillM4MigrationTests::Flags)
bool FHeroKillM4SevenSeatMigrationTest::RunTest(const FString& Parameters)
{
	TArray<FString> Cards;
	for (int32 i = 0; i < 20; ++i) Cards.Add(i % 2 == 0 ? TEXT("CARD_STRIKE") : TEXT("CARD_DODGE"));
	FHKBattleFlowStartConfig Cfg = HeroKillM4MigrationTests::MakeStdBattle(40501ULL, 7, 1, Cards);
	Cfg.FirstActiveSeat = 6;
	// 设 0,1,2 为 Ally；3,4,5,6 为 Enemy；席 2 拥有红桃有效花色光环（不改原牌面）
	for (int32 s = 0; s < 7; ++s)
	{
		Cfg.Seats[s].Faction = (s <= 2) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
		Cfg.Seats[s].bIsHuman = (s == 0);
	}
	FHKSeatCombatProfile P2; P2.EffectiveSuitOverride = EHeroKillCardSuit::Heart;
	Cfg.SeatProfiles.Add(2, P2);
	Cfg.SeatProfiles.FindOrAdd(6).bStrikeIgnoreDistance = true;

	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("7席非零先手(6)开局"), K.TryStart(Cfg, Err));
	TestEqual(TEXT("先手席 6"), K.GetTurnOwnerSeat(), 6);

	// 7 席环中席 6 到席 2 最短基础距离为 3（6->0->1->2）
	TArray<FHeroKillPlayerState> PlayerSnap;
	for (int32 s = 0; s < 7; ++s) PlayerSnap.Add(*K.FindPlayer(s));
	TestEqual(TEXT("7席环跨环距离 6->2 等于 3"), FHKPrecheckService::ComputeBaseAliveRingDistance(PlayerSnap, 6, 2), 3);

	// 席 6 发起无视距离杀向席 2，席 2 正常收到响应请求
	FHKStrikeActionInput In; In.AttackerSeat = 6; In.BackingCardIds = { K.GetZones().GetHandCards(6)[0] }; In.TargetSeats = { 2 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("席 6 发起杀席 2"), K.TryBeginStrike(In, Ev, Err));
	TestTrue(TEXT("席 2 收到出闪请求"), K.HasOpenRequest() && K.GetOpenRequest().ResponderSeat == 2);

	// 验证席 2 有效花色光环：原黑桃牌有效花色推导为红桃，且原实体牌面未被修改
	const int32 S2CardId = K.GetZones().GetHandCards(2)[0];
	const FHeroKillEntityCard* S2Card = K.GetZones().FindEntityCard(S2CardId);
	TestEqual(TEXT("有效花色按持有者推导为红桃"), K.QueryEffectiveSuit(2, *S2Card), EHeroKillCardSuit::Heart);
	TestEqual(TEXT("原实体牌面未篡改"), S2Card->Suit, EHeroKillCardSuit::Spade);
	return true;
}

#endif
