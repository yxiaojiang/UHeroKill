// 版权与工程归属：HeroKill
// 职责：实现 Step 11 无头用例 HeroKill.S11.*，核验意图取消、事件入栈、请求防重入、
//       子事件只恢复一次，以及轮末终局优先级和预算异常。
// 依赖：HeroKillCore 对局、事件栈和随机流。不实现攻防结算。
// 生命周期边界：Editor 测试运行期执行，纯内存。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Misc/AutomationTest.h"
#include "StaticData/HeroKillGameDataStore.h"

namespace HeroKillS11TestInternal
{
	FHeroKillHeroDefinition MakeHero(const TCHAR* HeroId, int32 Hp)
	{
		FHeroKillHeroDefinition Hero;
		Hero.HeroId = HeroId;
		Hero.Name = HeroId;
		Hero.MaxHp = FMath::Max(1, Hp);
		Hero.InitialHp = FMath::Max(1, Hp);
		Hero.InnateSkillIds.Add(TEXT("SKILL_DEMO_ONCE_DRAW"));
		return Hero;
	}

	bool StartBattle(FHeroKillBattle& Battle, int32 MaxRounds, int32 Budget, FString& Error)
	{
		FHeroKillBattleStartRequest Request;
		Request.BattleId = 11001ULL;
		Request.RuleSetId = TEXT("RULE_V1_DEMO");
		Request.ContentVersion = TEXT("0.1.0-demo");
		Request.Deck.DeckId = TEXT("DECK_S11");
		Request.Deck.Name = TEXT("Step11测试牌表");
		Request.Deck.Version = TEXT("0.1.0-test");
		Request.Deck.bShuffle = false;
		Request.Deck.bAllowDiscardRecycle = false;
		Request.Deck.ExpectedTotalCount = 8;
		FHeroKillDeckEntry Entry;
		Entry.CardId = TEXT("CARD_DEMO_STRIKE");
		Entry.Suit = EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(7, Entry.Rank);
		Entry.Count = 8;
		Request.Deck.Entries.Add(MoveTemp(Entry));
		Request.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4);
		Request.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 4);
		Request.OpeningCardsPerSeat = 1;
		Request.DrawPerTurn = 1;
		Request.MaxRounds = MaxRounds;
		Request.EventStackBudget = Budget;
		return Battle.TryStart(Request, Error);
	}

	bool ReachPlay(FHeroKillBattle& Battle, FString& Error)
	{
		return Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error);
	}

	bool FinishTurnFromPlay(FHeroKillBattle& Battle, FString& Error)
	{
		if (!Battle.TryEndPlay(Battle.GetActiveSeat(), Error))
		{
			return false;
		}
		const int32 Seat = Battle.GetActiveSeat();
		const TArray<int32> Hand = Battle.FindPlayer(Seat)->GetHandView(Battle.GetZones());
		if (Hand.Num() > 0 && Battle.GetPhase() == EHeroKillTurnPhase::Discard)
		{
			const int32 Limit = Battle.FindPlayer(Seat)->CurrentHp;
			if (Hand.Num() > Limit)
			{
				TArray<int32> Excess;
				for (int32 Index = 0; Index < Hand.Num() - Limit; ++Index)
				{
					Excess.Add(Hand[Index]);
				}
				if (!Battle.TryDiscardForTurn(Seat, Excess, Error))
				{
					return false;
				}
			}
			else if (!Battle.TryAdvancePhase(Error))
			{
				return false;
			}
		}
		return Battle.GetPhase() == EHeroKillTurnPhase::End && Battle.TryAdvancePhase(Error);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS11IntentTest,
	"HeroKill.S11.Intent.CancelThenCommit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 取消意图不移牌、不推进随机流。正式提交后才出现父事件号为 0 的事件。
 */
bool FHeroKillS11IntentTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS11TestInternal;

	FHeroKillGameDataStore Store;
	const FHeroKillDataLoadResult Loaded = Store.ReloadDefaultDemoBatch();
	TestTrue(TEXT("演示规则应能加载"), Loaded.bSuccess && Loaded.Snapshot.IsValid());
	if (Loaded.Snapshot.IsValid())
	{
		TestEqual(TEXT("演示最大轮数应为 200"), Loaded.Snapshot->MaxRounds, 200);
		TestEqual(TEXT("演示事件预算应为 256"), Loaded.Snapshot->EventStackBudget, 256);
	}

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("对局应进入出牌阶段"), StartBattle(Battle, 200, 256, Error) && ReachPlay(Battle, Error));
	const int32 CardId = Battle.FindPlayer(0)->GetHandView(Battle.GetZones())[0];
	const int32 HandCount = Battle.FindPlayer(0)->GetHandView(Battle.GetZones()).Num();
	const uint64 MoveSeq = Battle.GetZones().GetLastMoveSeq();
	const uint64 ShuffleDraws = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
	const uint64 SkillDraws = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
	const uint64 AiDraws = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);
	const int32 TurnCounter = Battle.FindPlayer(0)->PerTurnCounter;

	TestTrue(TEXT("应能记下出牌意图"), Battle.TrySetPlayIntent(0, CardId, 1, Error));
	TestTrue(TEXT("应能取消意图"), Battle.TryCancelPlayIntent(0, Error));
	TestEqual(TEXT("取消后手牌张数不变"), Battle.FindPlayer(0)->GetHandView(Battle.GetZones()).Num(), HandCount);
	TestEqual(TEXT("取消后移牌序号不变"), Battle.GetZones().GetLastMoveSeq(), MoveSeq);
	TestEqual(TEXT("取消后洗牌流不推进"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), ShuffleDraws);
	TestEqual(TEXT("取消后技能流不推进"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillDraws);
	TestEqual(TEXT("取消后电脑流不推进"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI), AiDraws);
	TestEqual(TEXT("取消后本回合计数不变"), Battle.FindPlayer(0)->PerTurnCounter, TurnCounter);
	TestEqual(TEXT("取消后事件栈仍为空"), Battle.GetEventCount(), 0);
	TestFalse(TEXT("取消后不能再提交"), FHeroKillBattleTestAccessor::TryCommitPlayIntent(Battle, 0, Error));

	TestTrue(TEXT("应能重新选择意图"), Battle.TrySetPlayIntent(0, CardId, 1, Error));
	TestTrue(TEXT("正式提交应成功"), FHeroKillBattleTestAccessor::TryCommitPlayIntent(Battle, 0, Error));
	TestEqual(TEXT("提交后栈中应有 1 个事件"), Battle.GetEventCount(), 1);
	const FHeroKillEventFrame* Root = Battle.GetEventFrame(0);
	if (TestNotNull(TEXT("根事件应存在"), Root))
	{
		TestEqual(TEXT("根事件号应为 1"), Root->EventId, 1ULL);
		TestEqual(TEXT("根事件的父事件号应为 0"), Root->ParentEventId, 0ULL);
	}
	TestEqual(TEXT("提交后手牌少一张"), Battle.FindPlayer(0)->GetHandView(Battle.GetZones()).Num(), HandCount - 1);
	TestEqual(TEXT("提交后的牌应在结算区"), Battle.GetZones().GetSettlementPile().Num(), 1);
	TestTrue(TEXT("夹具收尾根帧后应清空栈并弃置结算牌"), FHeroKillBattleTestAccessor::TryFinishRootEventForTest(Battle, 1ULL, Error));
	TestEqual(TEXT("收尾后事件栈应为空"), Battle.GetEventCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS11RequestAndChildTest,
	"HeroKill.S11.Event.RequestGuardAndSingleParentRestore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 错对局号、过期序号和错响应方都被拒绝。子事件出栈只把父游标恢复一次。
 */
bool FHeroKillS11RequestAndChildTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS11TestInternal;

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("对局应进入出牌阶段"), StartBattle(Battle, 200, 256, Error) && ReachPlay(Battle, Error));
	const int32 CardId = Battle.FindPlayer(0)->GetHandView(Battle.GetZones())[0];
	TestTrue(TEXT("先提交根事件"), Battle.TrySetPlayIntent(0, CardId, 1, Error) && FHeroKillBattleTestAccessor::TryCommitPlayIntent(Battle, 0, Error));
	TestTrue(TEXT("应能挂起并请求座位 1 响应"), FHeroKillBattleTestAccessor::TrySuspendForDecision(Battle, 1, { TEXT("Respond"), TEXT("Pass") }, Error));
	const FHeroKillDecisionRequest* Request = Battle.GetOpenRequest();
	if (!TestNotNull(TEXT("应有未完成请求"), Request))
	{
		return false;
	}
	const uint64 Seq = Request->RequestSeq;
	TestFalse(TEXT("旧对局号应被拒绝"), FHeroKillBattleTestAccessor::TrySubmitSkeletonDecision(Battle, 1ULL, Seq, 1, TEXT("Pass"), Error));
	TestFalse(TEXT("过期序号应被拒绝"), FHeroKillBattleTestAccessor::TrySubmitSkeletonDecision(Battle, 11001ULL, Seq + 1ULL, 1, TEXT("Pass"), Error));
	TestFalse(TEXT("非指定响应方应被拒绝"), FHeroKillBattleTestAccessor::TrySubmitSkeletonDecision(Battle, 11001ULL, Seq, 0, TEXT("Pass"), Error));
	TestTrue(TEXT("指定响应方用当前序号应通过"), FHeroKillBattleTestAccessor::TrySubmitSkeletonDecision(Battle, 11001ULL, Seq, 1, TEXT("Pass"), Error));
	TestFalse(TEXT("同一请求不能再提交一次"), FHeroKillBattleTestAccessor::TrySubmitSkeletonDecision(Battle, 11001ULL, Seq, 1, TEXT("Pass"), Error));
	TestTrue(TEXT("请求关闭后栈顶不再挂起"), Battle.GetEventFrame(0) != nullptr && !Battle.GetEventFrame(0)->bSuspended);

	TestTrue(TEXT("应能把父游标设为 4"), FHeroKillBattleTestAccessor::TrySetResumeCursor(Battle, 1ULL, 4, Error));
	TestTrue(TEXT("应能压入子事件"), FHeroKillBattleTestAccessor::TryPushChildEvent(Battle, Error));
	TestEqual(TEXT("子事件的父事件号应为 1"), Battle.GetEventFrame(1)->ParentEventId, 1ULL);
	TestTrue(TEXT("子事件在栈期间把父游标改成 7"), FHeroKillBattleTestAccessor::TrySetResumeCursor(Battle, 1ULL, 7, Error));
	TestTrue(TEXT("子事件出栈应成功"), FHeroKillBattleTestAccessor::TryPopChildEvent(Battle, Error));
	TestEqual(TEXT("父游标应恢复成压栈时的 4"), Battle.GetEventFrame(0)->ResumeCursor, 4);
	TestFalse(TEXT("不能把同一个子事件再出栈一次"), FHeroKillBattleTestAccessor::TryPopChildEvent(Battle, Error));
	TestEqual(TEXT("第二次出栈失败后父游标仍是 4"), Battle.GetEventFrame(0)->ResumeCursor, 4);
	TestTrue(TEXT("游标验证后由夹具完成根帧收尾"), FHeroKillBattleTestAccessor::TryFinishRootEventForTest(Battle, 1ULL, Error));
	TestEqual(TEXT("收尾后事件栈为空"), Battle.GetEventCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS11OutcomeTest,
	"HeroKill.S11.Outcome.PriorityAndBudget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 同死优先于平局，双空无进展是 DrawExhausted，有进展才轮到满轮平局。超预算不是平局。
 */
bool FHeroKillS11OutcomeTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS11TestInternal;

	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("同死夹具应开局"), StartBattle(Battle, 1, 8, Error));
		TestTrue(TEXT("双方体力降到 0"), FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 0, 0, Error) && FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 1, 0, Error));
		const TArray<int32> DrawIds = Battle.GetZones().GetDrawPile();
		TestTrue(TEXT("把摸牌堆挪走以便同时满足双空"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, DrawIds, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeRemoved(), Error));
		FHeroKillBattleTestAccessor::BeginRoundProgressWindow(Battle);
		TestFalse(TEXT("死亡座位不得推进阶段"), Battle.TryAdvancePhase(Error));
		TestEqual(TEXT("双方同死应判平局，而不是双空或满轮"), FHeroKillBattleTestAccessor::EvaluateRoundEnd(Battle), EHeroKillMatchOutcome::TieDeath);
	}

	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("单方死亡夹具应开局"), StartBattle(Battle, 1, 8, Error));
		TestTrue(TEXT("座位 1 死亡"), FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 1, 0, Error));
		TestTrue(TEXT("单方死亡走完存活座位 0"), ReachPlay(Battle, Error) && FinishTurnFromPlay(Battle, Error));
		TestEqual(TEXT("座位 0 存活应直接获胜，不把回合交给死人"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::Seat0Win);
		TestFalse(TEXT("终局后不得再推进阶段"), Battle.TryAdvancePhase(Error));
	}

	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("双空夹具应开局"), StartBattle(Battle, 1, 8, Error));
		const TArray<int32> DrawIds = Battle.GetZones().GetDrawPile();
		TestTrue(TEXT("双空夹具挪空摸牌堆"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, DrawIds, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeRemoved(), Error));
		FHeroKillBattleTestAccessor::BeginRoundProgressWindow(Battle);
		TestTrue(TEXT("双空夹具走完座位 0"), ReachPlay(Battle, Error) && FinishTurnFromPlay(Battle, Error));
		TestTrue(TEXT("双空夹具走完座位 1"), ReachPlay(Battle, Error) && FinishTurnFromPlay(Battle, Error));
		TestEqual(TEXT("双空且无进展应是 DrawExhausted，即使已经满轮"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::DrawExhausted);
	}

	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("满轮夹具应开局"), StartBattle(Battle, 1, 8, Error));
		TestTrue(TEXT("满轮夹具走完座位 0"), ReachPlay(Battle, Error) && FinishTurnFromPlay(Battle, Error));
		TestTrue(TEXT("满轮夹具走完座位 1"), ReachPlay(Battle, Error) && FinishTurnFromPlay(Battle, Error));
		TestEqual(TEXT("有摸牌进展且满一轮应是 DrawRoundLimit"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::DrawRoundLimit);
	}

	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("预算夹具应开局"), StartBattle(Battle, 1, 2, Error));
		const TArray<int32> DrawIds = Battle.GetZones().GetDrawPile();
		TestTrue(TEXT("预算夹具也把牌堆挪空"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, DrawIds, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeRemoved(), Error));
		TestFalse(TEXT("一次派发 3 个事件应超过预算 2"), FHeroKillBattleTestAccessor::TryDispatchEvents(Battle, 3, Error));
		TestEqual(TEXT("超预算应是 BudgetExceeded，不是平局"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::BudgetExceeded);
	}
	return true;
}
