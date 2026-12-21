// 版权与工程归属：HeroKill
// 职责：覆盖 Step 27 养成经济（权威阵营/元神/材料/双货币/商店/替换回滚/B30 免费降级与确认重置）、模拟局隔离与单事务结算（全表回滚/备份失败重试/零奖局）。
// 依赖：HeroKillData 养成与结算服务、HeroKillS27TestFixture.h 与 SQLiteCore。
// 生命周期边界：所有测试均在 Saved/TempS27Tests 隔离目录运行，绝不触碰真实 %LOCALAPPDATA%\HeroKill。

#include "CoreMinimal.h"
#include "HeroKillS27TestFixture.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "SQLiteDatabase.h"
#include "Storage/HeroKillProgressionService.h"
#include "Storage/HeroKillStorageService.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS27EconomyAndSettlementTest,
	"HeroKill.S27.Economy.UpgradeDetachShopDebugAndSettlement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS27EconomyAndSettlementTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS27TestInternal;
	const FHeroKillGameDataSnapshot Snap = MakeS27Snapshot();
	FHeroKillProgressionConfig Config = FHeroKillProgressionConfig::MakeDefaultConfig();
	Config.ShopPricesByItemId.Add(TEXT("MSEAL_B"), { TEXT("MSEAL_B"), TEXT("MainSeal"), 3, EHeroKillCurrencyType::Gold, 100 });
	Config.ShopPricesByItemId.Add(TEXT("SSEAL_FOUR_STAR"), { TEXT("SSEAL_FOUR_STAR"), TEXT("SupportSeal"), 4, EHeroKillCurrencyType::Ingot, 50 });
	Config.ShopPricesByItemId.Add(TEXT("SSEAL_DISABLED"), { TEXT("SSEAL_DISABLED"), TEXT("SupportSeal"), 1, EHeroKillCurrencyType::Gold, 10 });

	// ==================== 第一部分：养成经济、商店、替换回滚、B30 调试与重启回读 ====================
	{
		FScopedS27TempDir TempDir(TEXT("Economy"));
		FHeroKillStorageService Svc;
		if (!TestTrue(TEXT("初始化 V2 经济库"), Svc.OpenOrInitialize(MakeS27Options(TempDir.DirPath)).bSuccess)) return false;
		FHeroKillProgressionService Prog(Svc, Config, &Snap);
		TestTrue(TEXT("解锁武将甲(君)"), Prog.UpsertHeroRosterEntry({ TEXT("HERO_S27_A"), 3, 34, 0, true }).bSuccess);
		TestTrue(TEXT("解锁武将乙(臣)"), Prog.UpsertHeroRosterEntry({ TEXT("HERO_S27_B"), 3, 10, 0, true }).bSuccess);

		// 1. 余额不足拒升级/拒购买，零变更
		FHeroKillWalletState WLow;
		Prog.GetWallet(WLow);
		TestFalse(TEXT("金币不足拒升 34→35"), Prog.UpgradeHeroLevel(TEXT("HERO_S27_A")).bSuccess);
		int64 NoInst = 0;
		TestTrue(TEXT("补齐货币"), Prog.DebugGrantCurrency(10000, 300).bSuccess);

		// 2. 双货币英雄升级边界：34→35 金币，35→36 元宝
		FHeroKillWalletState W0, W1, W2;
		Prog.GetWallet(W0);
		TestTrue(TEXT("34→35 升级成功"), Prog.UpgradeHeroLevel(TEXT("HERO_S27_A")).bSuccess);
		Prog.GetWallet(W1);
		TestTrue(TEXT("34→35 只扣金币"), W1.Gold < W0.Gold && W1.Ingot == W0.Ingot);
		TestTrue(TEXT("35→36 升级成功"), Prog.UpgradeHeroLevel(TEXT("HERO_S27_A")).bSuccess);
		Prog.GetWallet(W2);
		TestTrue(TEXT("35→36 只扣元宝"), W2.Ingot < W1.Ingot && W2.Gold == W1.Gold);

		// 3. S27-R1-03 第 3 轮独立反例：HERO_S27_A(君) 严禁凭 臣 阵营材料升星
		{
			TestTrue(TEXT("创建1星20元神君阵营将丙"), Prog.UpsertHeroRosterEntry({ TEXT("HERO_S27_C"), 1, 1, 20, true }).bSuccess);
			TestTrue(TEXT("仅发放2个臣1阶材料"), Prog.DebugGrantMaterial(TEXT("MAT_CHEN_T1"), 2).bSuccess);
			FHeroKillWalletState PreWrong;
			Prog.GetWallet(PreWrong);
			TestFalse(TEXT("错误阵营升星必须拒绝"), Prog.UpgradeHeroStar(TEXT("HERO_S27_C"), TEXT("臣")).bSuccess);
			FHeroKillHeroRosterEntry AfterWrong;
			Prog.GetHeroRosterEntry(TEXT("HERO_S27_C"), AfterWrong);
			int64 ChenMat = 0;
			Prog.GetMaterialQuantity(TEXT("MAT_CHEN_T1"), ChenMat);
			FHeroKillWalletState PostWrong;
			Prog.GetWallet(PostWrong);
			TestEqual(TEXT("错阵营失败星级仍为1"), AfterWrong.Star, 1);
			TestEqual(TEXT("错阵营失败元神仍为20"), AfterWrong.Shards, static_cast<int64>(20));
			TestEqual(TEXT("错阵营失败材料仍为2"), ChenMat, static_cast<int64>(2));
			TestEqual(TEXT("错阵营失败金币不变"), PostWrong.Gold, PreWrong.Gold);
		}

		// 4. 元神不足拒升星；正常 君 3→4 升星原子扣 120 元神 + 材料 + 金币
		TestTrue(TEXT("发放君2阶材料"), Prog.DebugGrantMaterial(TEXT("MAT_JUN_T2"), 4).bSuccess);
		TestFalse(TEXT("0元神拒升星"), Prog.UpgradeHeroStar(TEXT("HERO_S27_A"), TEXT("君")).bSuccess);
		TestTrue(TEXT("补齐120元神"), Prog.UpsertHeroRosterEntry({ TEXT("HERO_S27_A"), 3, 36, 120, true }).bSuccess);
		TestTrue(TEXT("3→4 升星成功"), Prog.UpgradeHeroStar(TEXT("HERO_S27_A"), TEXT("君")).bSuccess);
		FHeroKillHeroRosterEntry AfterStar;
		Prog.GetHeroRosterEntry(TEXT("HERO_S27_A"), AfterStar);
		TestEqual(TEXT("升星后星级为4"), AfterStar.Star, 4);
		TestEqual(TEXT("升星后元神清零"), AfterStar.Shards, static_cast<int64>(0));

		// 5. 商店直购 3 星主印（金币）与真实 4 星辅印（元宝），拦截禁用/非法/未知印
		int64 MainInstId = 0, FourStarSupId = 0, SecondMainInstId = 0, BadInstId = 0;
		FHeroKillWalletState PreShop, PostGoldShop, PostIngotShop;
		Prog.GetWallet(PreShop);
		TestTrue(TEXT("直购3星主印(金币)"), Prog.PurchaseSealFromShop(TEXT("MSEAL_B"), MainInstId).bSuccess && MainInstId > 0);
		Prog.GetWallet(PostGoldShop);
		TestTrue(TEXT("3星直购只扣金币100"), PreShop.Gold - PostGoldShop.Gold == 100 && PostGoldShop.Ingot == PreShop.Ingot);
		TestTrue(TEXT("直购真实4星辅印(元宝)"), Prog.PurchaseSealFromShop(TEXT("SSEAL_FOUR_STAR"), FourStarSupId).bSuccess && FourStarSupId > 0);
		Prog.GetWallet(PostIngotShop);
		TestTrue(TEXT("4星直购只扣元宝50"), PostGoldShop.Ingot - PostIngotShop.Ingot == 50 && PostIngotShop.Gold == PostGoldShop.Gold);
		TestFalse(TEXT("商店拒绝禁用辅印"), Prog.PurchaseSealFromShop(TEXT("SSEAL_DISABLED"), NoInst).bSuccess);
		TestFalse(TEXT("B30 拒绝禁用辅印"), Prog.DebugGrantSeal(TEXT("SSEAL_DISABLED"), EHeroKillSealCategory::Support, 1, 1, BadInstId).bSuccess);
		TestFalse(TEXT("B30 拒绝 9星99级辅印"), Prog.DebugGrantSeal(TEXT("SSEAL_GREED_1"), EHeroKillSealCategory::Support, 9, 99, BadInstId).bSuccess);
		TestFalse(TEXT("B30 拒绝 UNKNOWN_SEAL"), Prog.DebugGrantSeal(TEXT("UNKNOWN_SEAL"), EHeroKillSealCategory::Support, 1, 1, BadInstId).bSuccess);
		TestTrue(TEXT("发放第二枚主印供替换回滚验证"), Prog.DebugGrantSeal(TEXT("MSEAL_B"), EHeroKillSealCategory::Main, 3, 1, SecondMainInstId).bSuccess);

		// 6. 内存重复材料合计不足拒升星
		{
			FHeroKillProgressionConfig DupRuleCfg = Config;
			FHeroKillHeroStarUpRule DupRule;
			DupRule.Faction = TEXT("君");
			DupRule.FromStar = 1;
			DupRule.ToStar = 2;
			DupRule.RequiredHeroShards = 20;
			DupRule.GoldCost = 10;
			DupRule.RequiredMaterials.Add({ TEXT("MAT_JUN_T1"), 4 });
			DupRule.RequiredMaterials.Add({ TEXT("MAT_JUN_T1"), 4 });
			DupRuleCfg.HeroStarUpRules = { DupRule };
			FHeroKillProgressionService DupProg(Svc, DupRuleCfg, &Snap);
			TestTrue(TEXT("仅发4个 MAT_JUN_T1(合计需8)"), DupProg.DebugGrantMaterial(TEXT("MAT_JUN_T1"), 4).bSuccess);
			TestFalse(TEXT("重复材料合计不足拒升星"), DupProg.UpgradeHeroStar(TEXT("HERO_S27_C"), TEXT("君")).bSuccess);
			int64 MatAfter = 0;
			DupProg.GetMaterialQuantity(TEXT("MAT_JUN_T1"), MatAfter);
			TestEqual(TEXT("材料仍为4"), MatAfter, static_cast<int64>(4));
		}

		// 7. 辅印双货币升级（34→35 金币，35→36 元宝）及装配后不超持有者等级
		{
			int64 Sup34Id = 0;
			TestTrue(TEXT("发放34级辅印"), Prog.DebugGrantSeal(TEXT("SSEAL_GREED_1"), EHeroKillSealCategory::Support, 1, 34, Sup34Id).bSuccess);
			TestTrue(TEXT("装备34级辅印到36级武将甲"), Prog.EquipSealToHero(TEXT("HERO_S27_A"), EHeroKillSealCategory::Support, 0, Sup34Id, Snap).bSuccess);
			FHeroKillWalletState Sw0, Sw1, Sw2;
			Prog.GetWallet(Sw0);
			TestTrue(TEXT("辅印34→35成功"), Prog.UpgradeSupportSealLevel(Sup34Id).bSuccess);
			Prog.GetWallet(Sw1);
			TestTrue(TEXT("辅印34→35只扣金币"), Sw1.Gold < Sw0.Gold && Sw1.Ingot == Sw0.Ingot);
			TestTrue(TEXT("辅印35→36成功"), Prog.UpgradeSupportSealLevel(Sup34Id).bSuccess);
			Prog.GetWallet(Sw2);
			TestTrue(TEXT("辅印35→36只扣元宝"), Sw2.Ingot < Sw1.Ingot && Sw2.Gold == Sw1.Gold);
			TestFalse(TEXT("已装辅印禁止升至37超过武将36级"), Prog.UpgradeSupportSealLevel(Sup34Id).bSuccess);

			// B30 免费降级至 10 级自动免费卸下 36 级辅印
			TArray<int64> AutoDetachedLv;
			TestTrue(TEXT("B30 免费降级至 10 级"), Prog.DebugSetHeroStarAndLevel(TEXT("HERO_S27_A"), 4, 10, AutoDetachedLv).bSuccess);
			TestTrue(TEXT("降级自动卸下超等级36级辅印"), AutoDetachedLv.Contains(Sup34Id));
			FHeroKillWalletState SwAfterDebug;
			Prog.GetWallet(SwAfterDebug);
			TestEqual(TEXT("B30 降级卸印零扣费"), SwAfterDebug.Ingot, Sw2.Ingot);
		}

		// 8. 一印禁多装、缺费拒拆、正常扣费拆印与替换扣费后写入失败整笔回滚
		TestTrue(TEXT("装备主印到将甲"), Prog.EquipSealToHero(TEXT("HERO_S27_A"), EHeroKillSealCategory::Main, 0, MainInstId, Snap).bSuccess);
		TestFalse(TEXT("同一印禁装到将乙"), Prog.EquipSealToHero(TEXT("HERO_S27_B"), EHeroKillSealCategory::Main, 0, MainInstId, Snap).bSuccess);
		{
			FHeroKillProgressionConfig NoFee = Config;
			NoFee.DetachIngotFeesByStar.Remove(3);
			FHeroKillProgressionService NoFeeProg(Svc, NoFee, &Snap);
			TestFalse(TEXT("缺3星拆印费拒拆"), NoFeeProg.DetachSealFromHero(TEXT("HERO_S27_A"), EHeroKillSealCategory::Main, 0, false).bSuccess);
		}
		{
			FSQLiteDatabase TrigDb;
			TrigDb.Open(*Svc.GetPaths().DatabasePath, ESQLiteDatabaseOpenMode::ReadWrite);
			TestTrue(TEXT("注入替换写失败触发器"), TrigDb.Execute(
				TEXT("CREATE TRIGGER block_replace BEFORE INSERT ON HeroEquippedSeals BEGIN SELECT RAISE(ABORT, 'block replace'); END;")));
			TrigDb.Close();
			FHeroKillWalletState PreRep, PostRep;
			Prog.GetWallet(PreRep);
			TestFalse(TEXT("替换写入失败必须回滚"), Prog.EquipSealToHero(TEXT("HERO_S27_A"), EHeroKillSealCategory::Main, 0, SecondMainInstId, Snap, false).bSuccess);
			Prog.GetWallet(PostRep);
			TestEqual(TEXT("替换回滚后元宝未扣"), PostRep.Ingot, PreRep.Ingot);
			TArray<FHeroKillSealSlot> SlotsAfter;
			TArray<int64> InstsAfter;
			Prog.GetHeroEquippedSlots(TEXT("HERO_S27_A"), SlotsAfter, InstsAfter);
			TestTrue(TEXT("替换回滚后原主印仍在槽0"), InstsAfter.Contains(MainInstId));
			FSQLiteDatabase DropTrig;
			DropTrig.Open(*Svc.GetPaths().DatabasePath, ESQLiteDatabaseOpenMode::ReadWrite);
			DropTrig.Execute(TEXT("DROP TRIGGER IF EXISTS block_replace;"));
			DropTrig.Close();
		}
		FHeroKillWalletState BeforeDetach, AfterDetach;
		Prog.GetWallet(BeforeDetach);
		TestTrue(TEXT("正常3星拆印成功"), Prog.DetachSealFromHero(TEXT("HERO_S27_A"), EHeroKillSealCategory::Main, 0, false).bSuccess);
		Prog.GetWallet(AfterDetach);
		TestEqual(TEXT("3星拆印扣40元宝"), BeforeDetach.Ingot - AfterDetach.Ingot, static_cast<int64>(40));

		// 9. B30 降星免费卸越界印 + 二次确认重置 + 重启回读
		TestTrue(TEXT("重装主印到槽0"), Prog.EquipSealToHero(TEXT("HERO_S27_A"), EHeroKillSealCategory::Main, 0, MainInstId, Snap, true).bSuccess);
		TArray<int64> AutoDetachedStar;
		TestTrue(TEXT("B30 降星至 1 星"), Prog.DebugSetHeroStarAndLevel(TEXT("HERO_S27_A"), 1, 1, AutoDetachedStar).bSuccess);
		TestTrue(TEXT("降星自动卸下越界主印"), AutoDetachedStar.Contains(MainInstId));
		TestFalse(TEXT("B30 重置未确认拒绝"), Prog.DebugResetAllProgression(false).bSuccess);
		TestTrue(TEXT("B30 重置确认成功"), Prog.DebugResetAllProgression(true).bSuccess);
		Svc.Close();

		FHeroKillStorageService Reopened;
		if (!TestTrue(TEXT("重置后重启打开"), Reopened.OpenOrInitialize(MakeS27Options(TempDir.DirPath)).bSuccess)) return false;
		FHeroKillProgressionService ProgRe(Reopened, Config, &Snap);
		FHeroKillWalletState ResetW;
		TArray<FHeroKillSealInstanceRecord> ResetSeals;
		ProgRe.GetWallet(ResetW);
		ProgRe.ListSealInventory(ResetSeals);
		TestTrue(TEXT("重启后钱包归零且未重发"), ResetW.Gold == 0 && ResetW.Ingot == 0 && !ResetW.bStarterGrantApplied);
		TestEqual(TEXT("重启后印库存为空"), ResetSeals.Num(), 0);
		Reopened.Close();
	}

	// ==================== 第二部分：模拟局字节隔离、全表回滚、备份失败重试与零奖局 ====================
	{
		FScopedS27TempDir TempDir(TEXT("Settlement"));
		FHeroKillStorageService Svc;
		if (!TestTrue(TEXT("初始化结算隔离库"), Svc.OpenOrInitialize(MakeS27Options(TempDir.DirPath)).bSuccess)) return false;
		FHeroKillProgressionService Prog(Svc, Config, &Snap);
		TestTrue(TEXT("初始化真人武将甲"), Prog.UpsertHeroRosterEntry({ TEXT("HERO_S27_A"), 3, 10, 0, true }).bSuccess);
		TestTrue(TEXT("初始化敌方武将乙"), Prog.UpsertHeroRosterEntry({ TEXT("HERO_S27_B"), 3, 10, 0, true }).bSuccess);

		auto MakeFullReq = [&](int64 BattleId, const TCHAR* Outcome, int32 WinnerSeat)
		{
			FHeroKillBattleSettlementRequest R;
			R.BattleId = BattleId;
			R.RuleSetId = TEXT("R1");
			R.ContentVersion = TEXT("0.2.0");
			R.AlgorithmVersion = TEXT("1.0");
			R.BattleSeed = 777;
			R.Outcome = Outcome;
			R.TotalRounds = 3;
			R.WinnerSeat = WinnerSeat;
			R.Seat0HeroId = TEXT("HERO_S27_A");
			R.Seat1HeroId = TEXT("HERO_S27_B");
			R.Participants = {
				{ 0, TEXT("HERO_S27_A"), TEXT("我方"), true, 3, 10, 100, WinnerSeat == 0 },
				{ 1, TEXT("HERO_S27_B"), TEXT("敌方"), false, 3, 10, 90, WinnerSeat == 1 }
			};
			R.Actions = { { 1, 0, TEXT("PlayCard"), TEXT("{}"), TEXT("Ok") } };
			R.SkillStats = { { TEXT("Innate:SKILL_INNATE_A"), TEXT("SKILL_INNATE_A"), 1, TEXT("PerEvent"), 1000, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0 } };
			return R;
		};

		// 1. S27-R1-04：模拟局真人主备原始字节零变化且不占用局号 100
		TArray<uint8> SimDbBefore, SimBakBefore, SimDbAfter, SimBakAfter;
		FFileHelper::LoadFileToArray(SimDbBefore, *Svc.GetPaths().DatabasePath);
		FFileHelper::LoadFileToArray(SimBakBefore, *Svc.GetPaths().LatestBackupPath);
		FHeroKillBattleSettlementRequest SimReq = MakeFullReq(100, TEXT("Victory"), 0);
		SimReq.bIsSimulation = true;
		const auto SimRes = Prog.SettleAndRecordBattleOutcome(SimReq);
		TestTrue(TEXT("模拟局隔离成功"), SimRes.Storage.bSuccess && SimRes.bSimulatedIsolated && !SimRes.bRewardsApplied);
		FFileHelper::LoadFileToArray(SimDbAfter, *Svc.GetPaths().DatabasePath);
		FFileHelper::LoadFileToArray(SimBakAfter, *Svc.GetPaths().LatestBackupPath);
		TestEqual(TEXT("模拟局主库原始字节零变化"), SimDbAfter, SimDbBefore);
		TestEqual(TEXT("模拟局备份原始字节零变化"), SimBakAfter, SimBakBefore);

		// 2. S27-R1-05 第 4 轮独立反例：缺参与者 / 全电脑伪真人胜利 / 双真人均必须拒绝且主备字节及钱包零变更
		{
			TArray<uint8> IdDbBefore, IdBakBefore, IdDbAfter, IdBakAfter;
			FHeroKillWalletState IdWalletBefore, IdWalletAfter;
			FFileHelper::LoadFileToArray(IdDbBefore, *Svc.GetPaths().DatabasePath);
			FFileHelper::LoadFileToArray(IdBakBefore, *Svc.GetPaths().LatestBackupPath);
			Prog.GetWallet(IdWalletBefore);

			FHeroKillBattleSettlementRequest NoPartReq = MakeFullReq(100, TEXT("Victory"), 0);
			NoPartReq.Participants.Reset();
			NoPartReq.RewardGold = 20;
			NoPartReq.RewardHeroShards = 5;
			NoPartReq.RewardHeroShardHeroId = TEXT("HERO_S27_A");
			TestEqual(TEXT("拒绝缺 Participants 的非模拟 Victory"),
				Prog.SettleAndRecordBattleOutcome(NoPartReq).Storage.ErrorCode, EHeroKillStorageErrorCode::InvalidInput);

			FHeroKillBattleSettlementRequest AllAiReq = MakeFullReq(102, TEXT("Victory"), 0);
			AllAiReq.Participants[0].bIsHuman = false;
			AllAiReq.Participants[1].bIsHuman = false;
			AllAiReq.RewardGold = 20;
			TestEqual(TEXT("拒绝全电脑伪真人 Victory（仅金币也必须拦截）"),
				Prog.SettleAndRecordBattleOutcome(AllAiReq).Storage.ErrorCode, EHeroKillStorageErrorCode::InvalidInput);

			FHeroKillBattleSettlementRequest TwoHumansReq = MakeFullReq(103, TEXT("Victory"), 0);
			TwoHumansReq.Participants[0].bIsHuman = true;
			TwoHumansReq.Participants[1].bIsHuman = true;
			TwoHumansReq.RewardGold = 20;
			TestEqual(TEXT("拒绝双真人模糊身份 Victory"),
				Prog.SettleAndRecordBattleOutcome(TwoHumansReq).Storage.ErrorCode, EHeroKillStorageErrorCode::InvalidInput);

			FFileHelper::LoadFileToArray(IdDbAfter, *Svc.GetPaths().DatabasePath);
			FFileHelper::LoadFileToArray(IdBakAfter, *Svc.GetPaths().LatestBackupPath);
			Prog.GetWallet(IdWalletAfter);
			FHeroKillStorageSnapshotInfo IdSnapInfo;
			Svc.GetSnapshotInfo(IdSnapInfo);
			TestEqual(TEXT("非法身份结算后主库字节零变化"), IdDbAfter, IdDbBefore);
			TestEqual(TEXT("非法身份结算后备份字节零变化"), IdBakAfter, IdBakBefore);
			TestEqual(TEXT("非法身份结算后战绩数仍为0"), IdSnapInfo.BattleRecordCount, static_cast<int64>(0));
			TestTrue(TEXT("非法身份结算后钱包零变化"), IdWalletAfter.Gold == IdWalletBefore.Gold && IdWalletAfter.Ingot == IdWalletBefore.Ingot);
		}

		// 3. 确定性预固定奖励与非法引用/身份拦截（含 S27-R1-05 第 3 轮 UNKNOWN_HERO 反例）
		FHeroKillBattleSettlementRequest Req = MakeFullReq(100, TEXT("Victory"), 0);
		FString RewardErr;
		TestTrue(TEXT("生成确定性预固定奖励"), FHeroKillProgressionService::ComputeDeterministicBattleReward(100, 777, 10, TEXT("HERO_S27_A"), Config, Req, RewardErr));
		Req.DroppedSeals = {
			{ TEXT("SSEAL_GREED_1"), EHeroKillSealCategory::Support, 1, 1 },
			{ TEXT("SSEAL_GREED_2"), EHeroKillSealCategory::Support, 2, 1 }
		};
		FHeroKillBattleSettlementRequest BadHeroReq = Req;
		BadHeroReq.RewardHeroShardHeroId = TEXT("UNKNOWN_HERO");
		TestFalse(TEXT("拒绝未知元神奖励英雄"), Prog.SettleAndRecordBattleOutcome(BadHeroReq).Storage.bSuccess);
		FHeroKillHeroRosterEntry PhantomHero;
		TestEqual(TEXT("未创建 UNKNOWN_HERO 档案"), Prog.GetHeroRosterEntry(TEXT("UNKNOWN_HERO"), PhantomHero).ErrorCode, EHeroKillStorageErrorCode::NotFound);

		FHeroKillBattleSettlementRequest BadWinnerReq = Req;
		BadWinnerReq.WinnerSeat = 1;
		TestFalse(TEXT("拒绝敌方赢家的 Victory 结算"), Prog.SettleAndRecordBattleOutcome(BadWinnerReq).Storage.bSuccess);
		FHeroKillBattleSettlementRequest BadDrawReq = MakeFullReq(101, TEXT("DrawExhausted"), 0);
		TestFalse(TEXT("拒绝带 WinnerSeat 的平局结算"), Prog.SettleAndRecordBattleOutcome(BadDrawReq).Storage.bSuccess);
		FHeroKillBattleSettlementRequest NegReq = Req;
		NegReq.RewardGold = -1;
		TestFalse(TEXT("拒绝负奖励"), Prog.SettleAndRecordBattleOutcome(NegReq).Storage.bSuccess);
		FHeroKillBattleSettlementRequest BadDropReq = Req;
		BadDropReq.BattleId = 200;
		BadDropReq.DroppedSeals = { { TEXT("UNKNOWN_SEAL"), EHeroKillSealCategory::Support, 1, 1 } };
		TestFalse(TEXT("拒绝 UNKNOWN_SEAL 掉印"), Prog.SettleAndRecordBattleOutcome(BadDropReq).Storage.bSuccess);

		// 3. 第 2 枚掉印失败全量回滚核对（四张战绩表 + 钱包 + 元神 + 材料 + 印库存）
		FHeroKillWalletState PreFailW;
		Prog.GetWallet(PreFailW);
		{
			FSQLiteDatabase TrigDb;
			TrigDb.Open(*Svc.GetPaths().DatabasePath, ESQLiteDatabaseOpenMode::ReadWrite);
			TestTrue(TEXT("注入第2枚掉印阻断触发器"), TrigDb.Execute(
				TEXT("CREATE TRIGGER block_second_drop BEFORE INSERT ON SealInventory WHEN NEW.SealId = 'SSEAL_GREED_2' BEGIN SELECT RAISE(ABORT, 'block drop'); END;")));
			TrigDb.Close();
		}
		const auto FailRes = Prog.SettleAndRecordBattleOutcome(Req);
		TestFalse(TEXT("第2枚掉印失败整笔回滚"), FailRes.Storage.bSuccess);
		TestEqual(TEXT("回滚清空 GrantedSealInstanceIds"), FailRes.GrantedSealInstanceIds.Num(), 0);
		TestFalse(TEXT("回滚置 bRewardsApplied=false"), FailRes.bRewardsApplied);
		{
			FSQLiteDatabase CheckDb;
			CheckDb.Open(*Svc.GetPaths().DatabasePath, ESQLiteDatabaseOpenMode::ReadOnly);
			for (const TCHAR* Tbl : { TEXT("BattleRecords"), TEXT("BattleParticipants"), TEXT("BattleActions"), TEXT("SkillStatistics") })
			{
				int64 Cnt = -1;
				CheckDb.Execute(*FString::Printf(TEXT("SELECT COUNT(*) FROM %s;"), Tbl),
					[&Cnt](const FSQLitePreparedStatement& R) { R.GetColumnValueByIndex(0, Cnt); return ESQLitePreparedStatementExecuteRowResult::Stop; });
				TestEqual(FString::Printf(TEXT("回滚后 %s 为 0"), Tbl), Cnt, static_cast<int64>(0));
			}
			CheckDb.Close();
			FHeroKillWalletState PostFailW;
			FHeroKillHeroRosterEntry PostFailH;
			int64 MatCnt = 0;
			TArray<FHeroKillSealInstanceRecord> SealsAfter;
			Prog.GetWallet(PostFailW);
			Prog.GetHeroRosterEntry(TEXT("HERO_S27_A"), PostFailH);
			Prog.GetMaterialQuantity(Req.DropMaterialId, MatCnt);
			Prog.ListSealInventory(SealsAfter);
			TestTrue(TEXT("回滚后钱包/元神/材料/印库存零变更"),
				PostFailW.Gold == PreFailW.Gold && PostFailW.Ingot == PreFailW.Ingot && PostFailH.Shards == 0 && MatCnt == 0 && SealsAfter.Num() == 0);
		}
		{
			FSQLiteDatabase DropTrig;
			DropTrig.Open(*Svc.GetPaths().DatabasePath, ESQLiteDatabaseOpenMode::ReadWrite);
			DropTrig.Execute(TEXT("DROP TRIGGER IF EXISTS block_second_drop;"));
			DropTrig.Close();
		}

		// 4. 主库提交但备份失败 -> 解锁后同 BattleId 幂等重试刷新备份且绝不重复发奖
		IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
		IFileHandle* LockBak = PlatformFile.OpenRead(*Svc.GetPaths().LatestBackupPath, /*bAllowWrite=*/false);
		if (!TestNotNull(TEXT("持有备份句柄以注入备份发布失败"), LockBak)) return false;
		const auto BakFailRes = Prog.SettleAndRecordBattleOutcome(Req);
		delete LockBak;
		TestTrue(TEXT("备份失败时主库仍成功提交"), BakFailRes.Storage.bSuccess && BakFailRes.Storage.bPrimaryCommitted && BakFailRes.bRewardsApplied);
		TestFalse(TEXT("明确报告备份失败"), BakFailRes.Storage.bBackupSucceeded);
		TestEqual(TEXT("首次提交发放2枚掉印"), BakFailRes.GrantedSealInstanceIds.Num(), 2);

		FHeroKillWalletState PostCommitW, PostRetryW;
		Prog.GetWallet(PostCommitW);
		const auto RetryRes = Prog.SettleAndRecordBattleOutcome(Req);
		TestTrue(TEXT("解锁后同ID幂等重试成功且刷新备份"), RetryRes.Storage.bSuccess && RetryRes.bAlreadySettled && !RetryRes.bRewardsApplied && RetryRes.Storage.bBackupSucceeded);
		Prog.GetWallet(PostRetryW);
		TestTrue(TEXT("幂等重试绝不重复发金币元宝"), PostRetryW.Gold == PostCommitW.Gold && PostRetryW.Ingot == PostCommitW.Ingot);

		// 5. 三类零奖局（败局与两类平局）零奖励零扣费
		int64 PreZeroMat = 0, PostZeroMat = 0;
		Prog.GetMaterialQuantity(Req.DropMaterialId, PreZeroMat);
		TArray<FHeroKillSealInstanceRecord> PreZeroSeals, PostZeroSeals;
		Prog.ListSealInventory(PreZeroSeals);
		FHeroKillHeroRosterEntry PreZeroH, PostZeroH;
		Prog.GetHeroRosterEntry(TEXT("HERO_S27_A"), PreZeroH);

		FHeroKillBattleSettlementRequest DefeatReq = MakeFullReq(401, TEXT("Defeat"), 1);
		DefeatReq.RewardGold = 100; DefeatReq.RewardIngot = 10; DefeatReq.RewardHeroShards = 5; DefeatReq.RewardHeroShardHeroId = TEXT("HERO_S27_A");
		FHeroKillBattleSettlementRequest Draw1 = MakeFullReq(402, TEXT("DrawExhausted"), -1);
		FHeroKillBattleSettlementRequest Draw2 = MakeFullReq(403, TEXT("DrawRoundLimit"), -1);
		for (const auto& Z : { DefeatReq, Draw1, Draw2 })
		{
			const auto ZRes = Prog.SettleAndRecordBattleOutcome(Z);
			TestTrue(TEXT("零奖局记录成功"), ZRes.Storage.bSuccess && !ZRes.bRewardsApplied);
		}
		FHeroKillWalletState PostZeroW;
		Prog.GetWallet(PostZeroW);
		Prog.GetMaterialQuantity(Req.DropMaterialId, PostZeroMat);
		Prog.ListSealInventory(PostZeroSeals);
		Prog.GetHeroRosterEntry(TEXT("HERO_S27_A"), PostZeroH);
		TestTrue(TEXT("三类零奖局零金币/元宝/元神/材料/掉印变动"),
			PostZeroW.Gold == PostRetryW.Gold && PostZeroW.Ingot == PostRetryW.Ingot
			&& PostZeroH.Shards == PreZeroH.Shards && PostZeroMat == PreZeroMat && PostZeroSeals.Num() == PreZeroSeals.Num());
	}

	// ==================== 第三部分：S27-R1-05 第 5 轮独立反例正式回归（缺敌席/双方同阵营/修正后首次发奖及幂等重试） ====================
	{
		FScopedS27TempDir TempDir(TEXT("SettlementR5"));
		FHeroKillStorageService Svc;
		if (!TestTrue(TEXT("初始化 R5 双人完整参与者回归库"), Svc.OpenOrInitialize(MakeS27Options(TempDir.DirPath)).bSuccess)) return false;
		FHeroKillProgressionService Prog(Svc, Config, &Snap);
		TestTrue(TEXT("初始化 R5 真人武将甲"), Prog.UpsertHeroRosterEntry({ TEXT("HERO_S27_A"), 3, 10, 0, true }).bSuccess);
		TestTrue(TEXT("初始化 R5 敌方武将乙"), Prog.UpsertHeroRosterEntry({ TEXT("HERO_S27_B"), 3, 10, 0, true }).bSuccess);

		auto MakeR5Req = [&](int64 BattleId, int32 WinnerSeat)
		{
			FHeroKillBattleSettlementRequest R;
			R.BattleId = BattleId;
			R.RuleSetId = TEXT("R1");
			R.ContentVersion = TEXT("0.2.0");
			R.AlgorithmVersion = TEXT("1.0");
			R.BattleSeed = 777;
			R.Outcome = TEXT("Victory");
			R.TotalRounds = 3;
			R.WinnerSeat = WinnerSeat;
			R.Seat0HeroId = TEXT("HERO_S27_A");
			R.Seat1HeroId = TEXT("HERO_S27_B");
			R.Participants = {
				{ 0, TEXT("HERO_S27_A"), TEXT("我方"), true, 3, 10, 100, WinnerSeat == 0 },
				{ 1, TEXT("HERO_S27_B"), TEXT("敌方"), false, 3, 10, 90, WinnerSeat == 1 }
			};
			R.Actions = { { 1, 0, TEXT("PlayCard"), TEXT("{}"), TEXT("Ok") } };
			R.SkillStats = { { TEXT("Innate:SKILL_INNATE_A"), TEXT("SKILL_INNATE_A"), 1, TEXT("PerEvent"), 1000, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0 } };
			return R;
		};

		FHeroKillBattleSettlementRequest Valid501 = MakeR5Req(501, 0);
		FString Err501;
		TestTrue(TEXT("501 预计算正式奖励成功"),
			FHeroKillProgressionService::ComputeDeterministicBattleReward(501, 777, 0, TEXT("HERO_S27_A"), Config, Valid501, Err501));

		FHeroKillBattleSettlementRequest Valid502 = MakeR5Req(502, 0);
		FString Err502;
		TestTrue(TEXT("502 预计算正式奖励成功"),
			FHeroKillProgressionService::ComputeDeterministicBattleReward(502, 777, 0, TEXT("HERO_S27_A"), Config, Valid502, Err502));

		auto VerifyFourTablesZero = [&]()
		{
			FSQLiteDatabase CheckDb;
			if (!TestTrue(TEXT("打开只读核验 R5 四表"), CheckDb.Open(*Svc.GetPaths().DatabasePath, ESQLiteDatabaseOpenMode::ReadOnly))) return;
			for (const TCHAR* Tbl : { TEXT("BattleRecords"), TEXT("BattleParticipants"), TEXT("BattleActions"), TEXT("SkillStatistics") })
			{
				int64 Cnt = -1;
				CheckDb.Execute(*FString::Printf(TEXT("SELECT COUNT(*) FROM %s;"), Tbl),
					[&Cnt](const FSQLitePreparedStatement& Row) { Row.GetColumnValueByIndex(0, Cnt); return ESQLitePreparedStatementExecuteRowResult::Stop; });
				TestEqual(FString::Printf(TEXT("R5 拒收后 %s 行数为 0"), Tbl), Cnt, static_cast<int64>(0));
			}
			CheckDb.Close();
		};

		TArray<uint8> DbBefore, BakBefore, DbAfter, BakAfter;
		FFileHelper::LoadFileToArray(DbBefore, *Svc.GetPaths().DatabasePath);
		FFileHelper::LoadFileToArray(BakBefore, *Svc.GetPaths().LatestBackupPath);
		FHeroKillWalletState WBefore;
		Prog.GetWallet(WBefore);
		TestEqual(TEXT("R5 初始金币为 500"), WBefore.Gold, static_cast<int64>(500));

		// 反例 1：BattleId=501，删除敌方座位 1，保留两席战绩字段，必须返回 InvalidInput 且零变更
		FHeroKillBattleSettlementRequest MissingOpp501 = Valid501;
		MissingOpp501.Participants.RemoveAt(1);
		const auto Res501Bad = Prog.SettleAndRecordBattleOutcome(MissingOpp501);
		TestEqual(TEXT("501 漏报敌席必须返回 InvalidInput"), Res501Bad.Storage.ErrorCode, EHeroKillStorageErrorCode::InvalidInput);
		TestFalse(TEXT("501 漏报敌席不得发奖或占用局号"), Res501Bad.Storage.bSuccess || Res501Bad.bRewardsApplied || Res501Bad.bAlreadySettled);

		// 反例 2：BattleId=502，两席均登记为我方且存活，赢家为电脑座位 1，必须返回 InvalidInput 且零变更
		FHeroKillBattleSettlementRequest SameFaction502 = Valid502;
		SameFaction502.WinnerSeat = 1;
		SameFaction502.Participants[0].Faction = TEXT("我方");
		SameFaction502.Participants[0].bSurvived = true;
		SameFaction502.Participants[1].Faction = TEXT("我方");
		SameFaction502.Participants[1].bSurvived = true;
		const auto Res502Bad = Prog.SettleAndRecordBattleOutcome(SameFaction502);
		TestEqual(TEXT("502 双方同阵营且电脑赢必须返回 InvalidInput"), Res502Bad.Storage.ErrorCode, EHeroKillStorageErrorCode::InvalidInput);
		TestFalse(TEXT("502 双方同阵营不得发奖或占用局号"), Res502Bad.Storage.bSuccess || Res502Bad.bRewardsApplied || Res502Bad.bAlreadySettled);

		// 反例 3：declared Seat0HeroId/Seat1HeroId 与参与者 HeroId 不一致必须拒收
		FHeroKillBattleSettlementRequest Mismatch503 = MakeR5Req(503, 0);
		Mismatch503.Seat1HeroId = TEXT("HERO_S27_A");
		TestEqual(TEXT("503 声明英雄与参与者不匹配必须返回 InvalidInput"),
			Prog.SettleAndRecordBattleOutcome(Mismatch503).Storage.ErrorCode, EHeroKillStorageErrorCode::InvalidInput);

		// 核验全部拒收后：四表、钱包、元神、材料、印库存与主备原始字节均零变更
		VerifyFourTablesZero();
		FHeroKillWalletState WAfterBad;
		FHeroKillHeroRosterEntry HAAfterBad, HBAfterBad;
		int64 MatAfterBad = 0;
		TArray<FHeroKillSealInstanceRecord> SealsAfterBad;
		Prog.GetWallet(WAfterBad);
		Prog.GetHeroRosterEntry(TEXT("HERO_S27_A"), HAAfterBad);
		Prog.GetHeroRosterEntry(TEXT("HERO_S27_B"), HBAfterBad);
		if (!Valid501.DropMaterialId.IsEmpty())
		{
			Prog.GetMaterialQuantity(Valid501.DropMaterialId, MatAfterBad);
		}
		Prog.ListSealInventory(SealsAfterBad);
		FFileHelper::LoadFileToArray(DbAfter, *Svc.GetPaths().DatabasePath);
		FFileHelper::LoadFileToArray(BakAfter, *Svc.GetPaths().LatestBackupPath);
		TestTrue(TEXT("R5 拒收后钱包/元神/材料/印库存零变更"),
			WAfterBad.Gold == WBefore.Gold && WAfterBad.Ingot == WBefore.Ingot
			&& HAAfterBad.Shards == 0 && HBAfterBad.Shards == 0 && MatAfterBad == 0 && SealsAfterBad.Num() == 0);
		TestEqual(TEXT("R5 拒收后主库字节零变化"), DbAfter, DbBefore);
		TestEqual(TEXT("R5 拒收后备份字节零变化"), BakAfter, BakBefore);

		// 修正 501 后同局号首次结算发奖成功，重复重试幂等零重复发奖
		const auto Res501Ok = Prog.SettleAndRecordBattleOutcome(Valid501);
		TestTrue(TEXT("501 修正后同局号首次结算发奖"),
			Res501Ok.Storage.bSuccess && Res501Ok.Storage.bPrimaryCommitted && Res501Ok.bRewardsApplied && !Res501Ok.bAlreadySettled);
		FHeroKillWalletState WAfter501;
		FHeroKillHeroRosterEntry HAAfter501;
		int64 MatAfter501 = 0;
		TArray<FHeroKillSealInstanceRecord> SealsAfter501;
		Prog.GetWallet(WAfter501);
		Prog.GetHeroRosterEntry(TEXT("HERO_S27_A"), HAAfter501);
		if (!Valid501.DropMaterialId.IsEmpty())
		{
			Prog.GetMaterialQuantity(Valid501.DropMaterialId, MatAfter501);
		}
		Prog.ListSealInventory(SealsAfter501);
		TestEqual(TEXT("501 首次发奖金币精确增量"), WAfter501.Gold - WBefore.Gold, Valid501.RewardGold);
		TestEqual(TEXT("501 首次发奖元宝精确增量"), WAfter501.Ingot - WBefore.Ingot, Valid501.RewardIngot);
		TestEqual(TEXT("501 首次发奖元神精确增量"), HAAfter501.Shards, Valid501.RewardHeroShards);
		TestEqual(TEXT("501 首次发奖材料精确增量"), MatAfter501, Valid501.DropMaterialCount);
		TestEqual(TEXT("501 首次发奖掉印数量一致"), SealsAfter501.Num(), Valid501.DroppedSeals.Num());

		const auto Res501Retry = Prog.SettleAndRecordBattleOutcome(Valid501);
		TestTrue(TEXT("501 重复重试幂等不重发"),
			Res501Retry.Storage.bSuccess && Res501Retry.bAlreadySettled && !Res501Retry.bRewardsApplied);
		FHeroKillWalletState WAfter501Retry;
		Prog.GetWallet(WAfter501Retry);
		TestTrue(TEXT("501 重试后金币元宝不变"), WAfter501Retry.Gold == WAfter501.Gold && WAfter501Retry.Ingot == WAfter501.Ingot);

		// 修正 502 后同局号首次结算发奖成功，重复重试幂等零重复发奖
		const auto Res502Ok = Prog.SettleAndRecordBattleOutcome(Valid502);
		TestTrue(TEXT("502 修正后同局号首次结算发奖"),
			Res502Ok.Storage.bSuccess && Res502Ok.Storage.bPrimaryCommitted && Res502Ok.bRewardsApplied && !Res502Ok.bAlreadySettled);
		FHeroKillWalletState WAfter502;
		Prog.GetWallet(WAfter502);
		TestEqual(TEXT("502 首次发奖金币精确增量"), WAfter502.Gold - WAfter501.Gold, Valid502.RewardGold);

		const auto Res502Retry = Prog.SettleAndRecordBattleOutcome(Valid502);
		TestTrue(TEXT("502 重复重试幂等不重发"),
			Res502Retry.Storage.bSuccess && Res502Retry.bAlreadySettled && !Res502Retry.bRewardsApplied);
		FHeroKillWalletState WAfter502Retry;
		Prog.GetWallet(WAfter502Retry);
		TestTrue(TEXT("502 重试后金币元宝不变"), WAfter502Retry.Gold == WAfter502.Gold && WAfter502Retry.Ingot == WAfter502.Ingot);
	}
	return true;
}
