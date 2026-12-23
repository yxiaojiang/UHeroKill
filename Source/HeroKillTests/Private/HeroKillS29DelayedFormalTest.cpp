// 版权与工程归属：HeroKill
// 职责：验证正式延时牌在默认对局中进入无懈与判定流程。
// 依赖：S29 正式牌夹具、HeroKillCore 与 UE AutomationTest。
// 生命周期边界：仅在 Editor 自动化测试期间使用。
#include "Misc/AutomationTest.h"
#include "Battle/HeroKillBattle.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "StaticData/HeroKillGameDataLoader.h"
#if WITH_DEV_AUTOMATION_TESTS
namespace HeroKillS29TestInternal
{
	FHeroKillDataLoadResult LoadOfficialCardsBatch();
	FHeroKillBattleStartRequest MakeOfficialBattleRequest(const FHeroKillGameDataSnapshot&, uint64, int32, const TArray<FHeroKillDeckEntry>&, int32);
	FHeroKillDeckEntry Entry(const TCHAR*, EHeroKillCardSuit, int32, int32);
	bool AdvanceToPlayPhase(FHeroKillBattle&, FString&);
	bool FinishCurrentSeatTurn(FHeroKillBattle&, int32, FString&);
	int32 FindHandCard(const FHeroKillBattle&, int32, const TCHAR*, int32);
	FHeroKillResponse MakeOpenResponse(const FHeroKillBattle&, const TCHAR*);
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29DefaultLightningTest,
	"HeroKill.S29.Lightning.DefaultJudgmentAndNullify",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroKillS29DefaultLightningTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29TestInternal;
	const auto Loaded = LoadOfficialCardsBatch();
	if (!TestTrue(TEXT("加载正式牌"), Loaded.bSuccess && Loaded.Snapshot.IsValid())) { return false; }
	const TArray<FHeroKillDeckEntry> Entries = {
		Entry(TEXT("CARD_LIGHTNING"), EHeroKillCardSuit::Spade, 1, 1),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 3, 1),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 10, 4),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 5, 1),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 11, 6) };
	FHeroKillBattle Battle;
	FString Err;
	if (!TestTrue(TEXT("默认对局开局"), Battle.TryStart(MakeOfficialBattleRequest(*Loaded.Snapshot, 29211, 2, Entries, 1), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("座位零进入出牌"), AdvanceToPlayPhase(Battle, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("挂手捧雷"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_LIGHTNING"), 0), {}, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("结束座位零"), FinishCurrentSeatTurn(Battle, 0, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("座位一进入出牌"), AdvanceToPlayPhase(Battle, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("结束座位一"), FinishCurrentSeatTurn(Battle, 1, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("启动手捧雷判定"), Battle.TryAdvancePhase(Err))) { AddError(Err); return false; }
	if (!TestNotNull(TEXT("默认路径产生无懈请求"), Battle.GetOpenRequest())) { return false; }
	TestEqual(TEXT("无懈请求类型"), Battle.GetOpenRequest()->Kind, EHeroKillRequestKind::TrickNullify);
	for (int32 i = 0; i < 2; ++i) { if (!TestTrue(TEXT("无懈环放弃"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err))) { AddError(Err); return false; } }
	TestEqual(TEXT("黑桃五造成三点雷伤"), Battle.FindPlayer(0)->CurrentHp, 1);
	TestTrue(TEXT("牌区守恒"), Battle.GetZones().VerifyConservation(Err));
	return true;
}
#endif
