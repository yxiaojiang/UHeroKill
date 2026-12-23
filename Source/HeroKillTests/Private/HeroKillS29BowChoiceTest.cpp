// 版权与工程归属：HeroKill
// 职责：验证正式霸王弓在双马并存时提供可选目标并执行所选分支。
// 依赖：S29 正式配表夹具、HeroKillCore 与 UE AutomationTest。
// 生命周期边界：仅在 Editor 自动化测试中使用。
#include "Misc/AutomationTest.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "StaticData/HeroKillGameDataLoader.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace HeroKillS29TestInternal
{
	FHeroKillDataLoadResult LoadOfficialCardsBatch();
	FHeroKillBattleStartRequest MakeOfficialBattleRequest(const FHeroKillGameDataSnapshot&, uint64, int32, const TArray<FHeroKillDeckEntry>&, int32);
	FHeroKillDeckEntry Entry(const TCHAR*, EHeroKillCardSuit, int32, int32);
	bool AdvanceToPlayPhase(FHeroKillBattle&, FString&);
	int32 FindHandCard(const FHeroKillBattle&, int32, const TCHAR*, int32);
	FHeroKillResponse MakeOpenResponse(const FHeroKillBattle&, const TCHAR*);
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29BowChoiceTest,
	"HeroKill.S29.OverlordBow.ChooseDefensiveHorse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroKillS29BowChoiceTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29TestInternal;
	const auto Loaded = LoadOfficialCardsBatch();
	if (!TestTrue(TEXT("加载正式牌"), Loaded.bSuccess && Loaded.Snapshot.IsValid())) { return false; }
	const TArray<FHeroKillDeckEntry> Entries = {
		Entry(TEXT("CARD_EQUIP_OVERLORD_BOW"), EHeroKillCardSuit::Heart, 5, 1),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7, 1),
		Entry(TEXT("CARD_EQUIP_HORSE_CHITU"), EHeroKillCardSuit::Heart, 5, 1),
		Entry(TEXT("CARD_EQUIP_HORSE_DILU"), EHeroKillCardSuit::Club, 5, 1),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 10, 8) };
	FHeroKillBattle Battle;
	FString Err;
	if (!TestTrue(TEXT("开局"), Battle.TryStart(MakeOfficialBattleRequest(*Loaded.Snapshot, 29210, 2, Entries, 2), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("进入出牌"), AdvanceToPlayPhase(Battle, Err))) { AddError(Err); return false; }
	const int32 Off = FindHandCard(Battle, 1, TEXT("CARD_EQUIP_HORSE_CHITU"), 0);
	const int32 Def = FindHandCard(Battle, 1, TEXT("CARD_EQUIP_HORSE_DILU"), 0);
	if (!TestTrue(TEXT("预置进攻马"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, {Off}, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::OffensiveHorse), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("预置防御马"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, {Def}, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::DefensiveHorse), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("装备霸王弓"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_EQUIP_OVERLORD_BOW"), 0), {}, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_STRIKE"), 0), {1}, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("目标放弃防御"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Err))) { AddError(Err); return false; }
	if (!TestNotNull(TEXT("出现霸王弓发动请求"), Battle.GetOpenRequest())) { return false; }
	if (!TestTrue(TEXT("发动霸王弓"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Activate")), Err))) { AddError(Err); return false; }
	if (!TestNotNull(TEXT("双马提供选择"), Battle.GetOpenRequest())) { return false; }
	TestTrue(TEXT("允许选择进攻马"), Battle.GetOpenRequest()->AllowedBranches.Contains(TEXT("OffensiveHorse")));
	TestTrue(TEXT("允许选择防御马"), Battle.GetOpenRequest()->AllowedBranches.Contains(TEXT("DefensiveHorse")));
	FHeroKillResponse Choice = MakeOpenResponse(Battle, TEXT("SelectTarget"));
	Choice.ChosenBranch = TEXT("DefensiveHorse");
	if (!TestTrue(TEXT("选择防御马"), Battle.TrySubmitResponse(Choice, Err))) { AddError(Err); return false; }
	TestEqual(TEXT("进攻马仍在"), Battle.GetZones().GetEquipmentCardInSlot(1, EHeroKillEquipmentSlot::OffensiveHorse), Off);
	TestEqual(TEXT("防御马已被弃置"), Battle.GetZones().GetEquipmentCardInSlot(1, EHeroKillEquipmentSlot::DefensiveHorse), FHeroKillEntityCard::InvalidEntityCardId);
	TestTrue(TEXT("牌区守恒"), Battle.GetZones().VerifyConservation(Err));
	return true;
}
#endif
