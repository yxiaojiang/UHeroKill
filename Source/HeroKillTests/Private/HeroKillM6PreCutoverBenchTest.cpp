// 版权与工程归属：HeroKill
// 职责：Step M6 新内核性能与热路径零 UObject 门禁（切流前同机双核对照已留证：New Avg=0.0525ms P95=0.0554ms vs Legacy Avg=0.0231ms P95=0.0247ms；切流拆旧后持续守护新内核均值/P95 < 5ms、峰值预算与热路径零 UObject）。
// 依赖：AutomationTest、HKBattleFlowKernel.h、UObject/UObjectArray.h。
// 生命周期边界：纯内存无头性能门禁。

#include "CoreMinimal.h"
#include "HAL/PlatformTime.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"
#include "UObject/UObjectArray.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHKM6PreCutoverPerformanceBenchTest,
	"HeroKill.M6.Bench.SameMachinePerformanceAndZeroUObject",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHKM6PreCutoverPerformanceBenchTest::RunTest(const FString& Parameters)
{
	constexpr int32 Iterations = 200;
	TArray<double> NewKernelMs;
	NewKernelMs.Reserve(Iterations);

	auto MakeNewCfg = [](uint64 Seed)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Seed;
		Cfg.BattleSeed = Seed;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2;
		Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_M6_BENCH");
		Cfg.Deck.Name = TEXT("M6 性能基准牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 8; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = (i % 2 == 0) ? TEXT("CARD_STRIKE") : TEXT("CARD_OTHER");
			E.Suit = EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < 2; ++s)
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
	};

	const int32 UObjBefore = GUObjectArray.GetObjectArrayNum();
	int32 PeakBudget = 0;
	FString Err;

	for (int32 i = 0; i < Iterations; ++i)
	{
		const double T0 = FPlatformTime::Seconds();
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("新内核开局"), K.TryStart(MakeNewCfg(70000ULL + i), Err))) return false;
		FHKStrikeActionInput In;
		In.AttackerSeat = 0;
		In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
		In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("新内核出杀"), K.TryBeginStrike(In, Ev, Err))) return false;
		FHKFlowDecisionSubmission Decl;
		Decl.BattleId = K.GetBattleId();
		Decl.RequestSeq = K.GetOpenRequest().RequestSeq;
		Decl.ResponderSeat = K.GetOpenRequest().ResponderSeat;
		Decl.Kind = K.GetOpenFlowRequestKind();
		Decl.bAccept = false;
		if (!TestTrue(TEXT("新内核弃闪承伤"), K.SubmitDecision(Decl, Err))) return false;
		PeakBudget = FMath::Max(PeakBudget, K.GetBudget().UsedCount);
		NewKernelMs.Add((FPlatformTime::Seconds() - T0) * 1000.0);
	}

	const int32 UObjDelta = GUObjectArray.GetObjectArrayNum() - UObjBefore;
	NewKernelMs.Sort();
	double SumNew = 0.0;
	for (double V : NewKernelMs) { SumNew += V; }
	const double AvgNew = SumNew / Iterations;
	const double P95New = NewKernelMs[FMath::Clamp(static_cast<int32>(Iterations * 0.95), 0, Iterations - 1)];

	AddInfo(FString::Printf(
		TEXT("M6 Post-Cutover Perf (N=%d): NewKernel Avg=%.4fms P95=%.4fms | PeakBudget=%d/256 | UObjectDelta=%d"),
		Iterations, AvgNew, P95New, PeakBudget, UObjDelta));

	TestEqual(TEXT("热路径 UObject 增量为 0"), UObjDelta, 0);
	TestTrue(TEXT("新内核单局均值 < 5ms"), AvgNew < 5.0);
	TestTrue(TEXT("新内核单局 P95 < 5ms"), P95New < 5.0);
	TestTrue(TEXT("峰值预算 <= 64/256"), PeakBudget <= 64);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
