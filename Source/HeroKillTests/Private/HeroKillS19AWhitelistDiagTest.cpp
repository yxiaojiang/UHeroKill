// 职责：覆盖 Step 19A 第 5 轮白名单内嵌零字符与转义保真定向回归，验证杀与锦囊超限诊断不截断、不碰撞。
// 依赖：HeroKillCore 对局与攻防/锦囊结算入口，UE 自动化测试框架。
// 生命周期边界：仅在 Editor 测试模块运行，构造纯内存对局，不修改工程配置或磁盘资产。

#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Effects/HeroKillTrickPlay.h"
#include "Misc/AutomationTest.h"

namespace HeroKillS19AR5TestInternal
{
	/** 构造包含内嵌 U+0000 与后缀的带长度字符串，用于验证格式化器不按 C 字符串截断。 */
	static FString MakeEmbeddedZeroString(const FString& Prefix, TCHAR Suffix)
	{
		TArray<TCHAR> Buffer;
		Buffer.Reserve(Prefix.Len() + 2);
		Buffer.Append(*Prefix, Prefix.Len());
		Buffer.Add(TCHAR(0));
		Buffer.Add(Suffix);
		return FString::ConstructFromPtrSize(Buffer.GetData(), Buffer.Num());
	}

	/** 构造预算为 1 的最小双座位开局请求，牌序固定为座位 0 持攻/锦囊牌、座位 1 持响应牌。 */
	static FHeroKillBattleStartRequest MakeBudget1StartRequest(
		uint64 BattleId,
		const FString& ActionCardId,
		const FString& ResponseCardId)
	{
		FHeroKillCardRank Rank;
		FHeroKillCardRank::TryCreatePhysical(7, Rank);

		FHeroKillBattleStartRequest Start;
		Start.BattleId = BattleId;
		Start.BattleSeed = 2026121405ULL;
		Start.RuleSetId = TEXT("RULE_V1_DEMO");
		Start.ContentVersion = TEXT("0.1.0-demo");
		Start.Deck.DeckId = TEXT("DECK_S19A_R5_ZERO_CHAR");
		Start.Deck.Name = TEXT("19A第5轮内嵌零字符白名单牌表");
		Start.Deck.Version = TEXT("0.1.0-test");
		Start.Deck.bShuffle = false;
		Start.Deck.bAllowDiscardRecycle = true;
		Start.OpeningCardsPerSeat = 1;
		Start.DrawPerTurn = 1;
		Start.EventStackBudget = 1;

		Start.Seat0Hero.HeroId = TEXT("HERO_S19A_R5_0");
		Start.Seat0Hero.Name = TEXT("先手测试英雄");
		Start.Seat0Hero.InitialHp = 3;
		Start.Seat0Hero.MaxHp = 3;
		Start.Seat1Hero = Start.Seat0Hero;
		Start.Seat1Hero.HeroId = TEXT("HERO_S19A_R5_1");
		Start.Seat1Hero.Name = TEXT("后手测试英雄");

		// 按固定顺序放入 3 张实体牌：实体 1 发给座位 0，实体 2 发给座位 1，实体 3 留在摸牌堆。
		const TArray<FString> CardIds = { ActionCardId, ResponseCardId, TEXT("CARD_OTHER") };
		for (const FString& Id : CardIds)
		{
			FHeroKillDeckEntry Entry;
			Entry.CardId = Id;
			Entry.Suit = EHeroKillCardSuit::Spade;
			Entry.Rank = Rank;
			Entry.Count = 1;
			Start.Deck.Entries.Add(Entry);
			++Start.Deck.ExpectedTotalCount;
		}
		return Start;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19AR5WhitelistEmbeddedZeroTest,
	"HeroKill.S19A.R5.WhitelistEmbeddedZeroDiagnostics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 覆盖 S19A-R1-02 第 4 轮恢复条件：
 * 验证杀与锦囊正式入口接受含内嵌 U+0000 的白名单项时：
 * 1. 普通同前缀项允许交牌（触发子事件预算超限），含零字符项拒绝交牌并保持请求挂起；
 * 2. 提交 Pass/Resolve 在扣血前触发超限时，普通项、含零字符项与字面量 "\u0000" 项
 *    三者的 RootCommand、OperationInputs、InputSequence 均完整保留且两两可区分。
 */
bool FHeroKillS19AR5WhitelistEmbeddedZeroTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19AR5TestInternal;

	for (bool bTrick : { false, true })
	{
		const FString Label = bTrick ? TEXT("锦囊") : TEXT("杀");
		const FString ActionCardId = bTrick ? TEXT("CARD_DEMO_DRAW_TWO") : TEXT("CARD_DEMO_STRIKE");
		const FString RespCardId = bTrick ? TEXT("CARD_DEMO_NULLIFY") : TEXT("CARD_DEMO_DODGE");
		const FString FieldPrefix = bTrick ? TEXT("Nullify=") : TEXT("Responses=");
		const FString EmbeddedZero = MakeEmbeddedZeroString(RespCardId, TEXT('X'));
		const FString LiteralEscape = RespCardId + TEXT("\\u0000X");

		TestEqual(Label + TEXT("带长度字符串保留零字符与后缀"), EmbeddedZero.Len(), RespCardId.Len() + 2);

		auto BeginPlay = [&](FHeroKillBattle& Battle, uint64 BattleId, const TArray<FString>& Whitelist) -> bool
		{
			FString Error;
			const FHeroKillBattleStartRequest Start = MakeBudget1StartRequest(BattleId, ActionCardId, RespCardId);
			const bool bReady = Battle.TryStart(Start, Error)
				&& Battle.TryAdvancePhase(Error)
				&& Battle.TryAdvancePhase(Error)
				&& Battle.TryAdvancePhase(Error);
			if (!TestTrue(Label + TEXT("开局并推进到出牌阶段"), bReady))
			{
				AddError(Error);
				return false;
			}
			FHeroKillTrickTarget Target;
			Target.Seat = 1;
			Target.EffectKind = 1;
			Target.Amount = 3;
			Target.EffectSeat = 1;
			const bool bOpened = bTrick
				? FHeroKillBattleTestAccessor::TryBeginTrickForTest(Battle, 1, { Target }, Whitelist, Error)
				: FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 3, Whitelist, 1, Error);
			return TestTrue(Label + TEXT("正式入口接受白名单并打开响应请求"), bOpened && Battle.GetOpenRequest() != nullptr);
		};

		auto SubmitCurrent = [&](FHeroKillBattle& Battle, bool bGiveCard)
		{
			const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
			if (!TestNotNull(Label + TEXT("存在挂起的响应请求"), Open))
			{
				return;
			}
			FHeroKillResponse Response;
			Response.BattleId = Open->BattleId;
			Response.RequestSeq = Open->RequestSeq;
			Response.ResponderSeat = Open->ResponderSeat;
			Response.Kind = Open->Kind;
			Response.ChosenAction = bGiveCard
				? (bTrick ? TEXT("Nullify") : TEXT("Defend"))
				: (bTrick ? TEXT("Resolve") : TEXT("Pass"));
			Response.EntityCardId = bGiveCard ? 2 : 0;
			FString Error;
			TestFalse(Label + TEXT("预算为 1 时交牌或放行均无法完成"), Battle.TrySubmitResponse(Response, Error));
		};

		auto RunOverflow = [&](uint64 BattleId, const TArray<FString>& Whitelist) -> FHeroKillBudgetDiagnostic
		{
			FHeroKillBattle Battle;
			if (BeginPlay(Battle, BattleId, Whitelist))
			{
				SubmitCurrent(Battle, false);
				TestEqual(Label + TEXT("在扣血前触发预算超限"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::BudgetExceeded);
				TestEqual(Label + TEXT("拦截后目标体力保持 3"), Battle.FindPlayer(1)->CurrentHp, 3);
			}
			return Battle.GetBudgetDiagnostic();
		};

		// 1. 验证响应匹配行为差异：普通项通过预检并触发子事件超限，含零字符项被预检拒绝且保留请求。
		FHeroKillBattle PlainGiveBattle;
		FHeroKillBattle ZeroGiveBattle;
		if (BeginPlay(PlainGiveBattle, bTrick ? 19501ULL : 19511ULL, { RespCardId })
			&& BeginPlay(ZeroGiveBattle, bTrick ? 19502ULL : 19512ULL, { EmbeddedZero }))
		{
			SubmitCurrent(PlainGiveBattle, true);
			SubmitCurrent(ZeroGiveBattle, true);
			TestEqual(Label + TEXT("普通白名单允许交牌并触发子事件预算超限"), PlainGiveBattle.GetMatchOutcome(), EHeroKillMatchOutcome::BudgetExceeded);
			TestNotNull(Label + TEXT("含零字符白名单拒绝交牌并保持请求挂起"), ZeroGiveBattle.GetOpenRequest());
		}

		// 2. 验证相同 Pass/Resolve 超限时，普通项、含零字符项与字面量 "\u0000" 项的诊断均两两可区分。
		const FHeroKillBudgetDiagnostic PlainDiag = RunOverflow(bTrick ? 19503ULL : 19513ULL, { RespCardId });
		const FHeroKillBudgetDiagnostic ZeroDiag = RunOverflow(bTrick ? 19504ULL : 19514ULL, { EmbeddedZero });
		const FHeroKillBudgetDiagnostic LiteralDiag = RunOverflow(bTrick ? 19505ULL : 19515ULL, { LiteralEscape });

		TestTrue(Label + TEXT("普通项超限诊断有效"), PlainDiag.bValid);
		TestTrue(Label + TEXT("含零字符项超限诊断有效"), ZeroDiag.bValid);
		TestTrue(Label + TEXT("字面量转义项超限诊断有效"), LiteralDiag.bValid);

		TestTrue(Label + TEXT("含零字符项编码保留 \\u0000 与后缀 X"),
			ZeroDiag.RootCommand.Contains(FieldPrefix + TEXT("1:[\"") + RespCardId + TEXT("\\u0000X\"]")));
		TestTrue(Label + TEXT("字面量反斜杠项双倍转义避免与零字符碰撞"),
			LiteralDiag.RootCommand.Contains(FieldPrefix + TEXT("1:[\"") + RespCardId + TEXT("\\\\u0000X\"]")));

		TestNotEqual(Label + TEXT("普通项与含零字符项的 RootCommand 必须可区分"), PlainDiag.RootCommand, ZeroDiag.RootCommand);
		TestTrue(Label + TEXT("普通项与含零字符项的 OperationInputs 必须可区分"), PlainDiag.OperationInputs != ZeroDiag.OperationInputs);
		TestTrue(Label + TEXT("普通项与含零字符项的 InputSequence 必须可区分"), PlainDiag.InputSequence != ZeroDiag.InputSequence);

		TestNotEqual(Label + TEXT("含零字符项与字面量项的 RootCommand 必须可区分"), ZeroDiag.RootCommand, LiteralDiag.RootCommand);
		TestTrue(Label + TEXT("含零字符项与字面量项的 OperationInputs 必须可区分"), ZeroDiag.OperationInputs != LiteralDiag.OperationInputs);
		TestTrue(Label + TEXT("含零字符项与字面量项的 InputSequence 必须可区分"), ZeroDiag.InputSequence != LiteralDiag.InputSequence);
	}
	return true;
}
