// 版权与工程归属：HeroKill
// 职责：覆盖 Step 26 已存配装静态数据重校验（失效槽位精确定位并保留原方案）与全量印/冲突/重点组合无头配装回归。
// 依赖：HeroKillData 快照加载器、存储服务、配装校验器与 HeroKillCore 对局印槽。
// 生命周期边界：仅在 Editor 自动化测试内运行，使用隔离临时数据库目录。

#include "Misc/AutomationTest.h"

#include "HAL/FileManager.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "StaticData/HeroKillGameDataStore.h"
#include "Storage/HeroKillLoadoutValidator.h"
#include "Storage/HeroKillStorageService.h"

namespace HeroKillS26LoadoutTestInternal
{
	struct FScopedLoadoutTempDir
	{
		FString DirPath;
		explicit FScopedLoadoutTempDir(const TCHAR* Tag)
		{
			DirPath = FPaths::ConvertRelativePathToFull(
				FPaths::Combine(
					FPaths::ProjectSavedDir(),
					TEXT("TempS26LoadoutTests"),
					FString::Printf(TEXT("%s_%s"), Tag, *FGuid::NewGuid().ToString(EGuidFormats::Digits))));
			IFileManager::Get().MakeDirectory(*DirPath, true);
		}
		~FScopedLoadoutTempDir()
		{
			IFileManager::Get().DeleteDirectory(*DirPath, false, true);
		}
	};

	FHeroKillGameDataSnapshot MakeSlotEnabledDemoSnapshot(const FHeroKillGameDataSnapshot& Base)
	{
		FHeroKillGameDataSnapshot Copy = Base;
		if (FHeroKillHeroDefinition* Vanguard = Copy.HeroesById.Find(TEXT("HERO_DEMO_VANGUARD")))
		{
			Vanguard->MainSealSlotCount = 1;
			Vanguard->SupportSealSlotCount = 2;
		}
		if (FHeroKillHeroDefinition* Strategist = Copy.HeroesById.Find(TEXT("HERO_DEMO_STRATEGIST")))
		{
			Strategist->MainSealSlotCount = 1;
			Strategist->SupportSealSlotCount = 2;
		}
		return Copy;
	}

	FHKBattleFlowStartConfig MakeKernelConfigFromSnapshot(
		const FHeroKillGameDataSnapshot& Snapshot,
		const FHeroKillSavedLoadout& Seat0Loadout)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = 2601ULL;
		Cfg.BattleSeed = 2601ULL;
		Cfg.OpeningCardsPerSeat = Snapshot.InitialHandSize > 0 ? Snapshot.InitialHandSize : 4;
		Cfg.BaseDrawPerTurn = Snapshot.DrawPerTurn > 0 ? Snapshot.DrawPerTurn : 2;
		Cfg.MaxRounds = Snapshot.MaxRounds;
		Cfg.MaxRootBudget = Snapshot.EventStackBudget;
		Cfg.bStartInPlayPhase = false;
		Cfg.LoadoutCatalog.CardsById = Snapshot.CardsById;
		Cfg.LoadoutCatalog.SkillsById = Snapshot.SkillsById;
		for (auto& SkPair : Cfg.LoadoutCatalog.SkillsById)
		{
			if (SkPair.Value.TriggerMode != EHeroKillSkillTriggerMode::Active && SkPair.Value.ListenTiming.IsEmpty())
			{
				SkPair.Value.ListenTiming = TEXT("OnDamageTaken");
			}
		}
		Cfg.LoadoutCatalog.MainSealsById = Snapshot.MainSealsById;
		Cfg.LoadoutCatalog.SupportSealsById = Snapshot.SupportSealsById;
		for (const auto& Pair : Snapshot.DecksById)
		{
			Cfg.Deck = Pair.Value;
			break;
		}
		const FHeroKillHeroDefinition& Hero0 = Snapshot.HeroesById.FindChecked(Seat0Loadout.HeroId);
		const FString Seat1HeroId = Seat0Loadout.HeroId == TEXT("HERO_DEMO_VANGUARD")
			? TEXT("HERO_DEMO_STRATEGIST") : TEXT("HERO_DEMO_VANGUARD");
		const FHeroKillHeroDefinition& Hero1 = Snapshot.HeroesById.FindChecked(Seat1HeroId);
		for (int32 s = 0; s < 2; ++s)
		{
			const FHeroKillHeroDefinition& H = (s == 0) ? Hero0 : Hero1;
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = H.MaxHp;
			Seat.InitialHp = H.InitialHp > 0 ? H.InitialHp : H.MaxHp;
			Cfg.Seats.Add(Seat);
			FHKSeatLoadoutConfig Loadout;
			Loadout.Mode = EHeroKillLoadoutMode::Demo;
			Loadout.Hero = H;
			if (s == 0) Loadout.Slots = Seat0Loadout.Slots;
			Cfg.SeatLoadouts.Add(s, Loadout);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS26StaleLoadoutDiagnosticsTest,
	"HeroKill.S26.Loadout.StaleStaticDataSlotDiagnostics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS26StaleLoadoutDiagnosticsTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS26LoadoutTestInternal;

	FHeroKillGameDataStore Store;
	const FHeroKillDataLoadResult DemoLoad = Store.ReloadDefaultDemoBatch();
	if (!TestTrue(TEXT("加载默认演示静态快照"), DemoLoad.bSuccess && DemoLoad.Snapshot.IsValid())) return false;

	const FHeroKillGameDataSnapshot SnapshotV1 = MakeSlotEnabledDemoSnapshot(*DemoLoad.Snapshot);
	FScopedLoadoutTempDir TempDir(TEXT("StaleLoadout"));
	FHeroKillStorageOptions Options;
	Options.StorageRootDir = TempDir.DirPath;

	FHeroKillStorageService Service;
	if (!TestTrue(TEXT("初始化测试数据库"), Service.OpenOrInitialize(Options).bSuccess)) return false;

	FHeroKillSavedLoadout Saved;
	Saved.LoadoutId = 20001;
	Saved.Name = TEXT("演武混合配装");
	Saved.HeroId = TEXT("HERO_DEMO_VANGUARD");
	Saved.ContentVersion = SnapshotV1.ContentVersion;
	Saved.Slots.Add({EHeroKillSealCategory::Main, 0, TEXT("MSEAL_DEMO_AEGIS"), 3});
	Saved.Slots.Add({EHeroKillSealCategory::Support, 0, TEXT("SSEAL_DEMO_PROB_BOOST"), 5});
	Saved.Slots.Add({EHeroKillSealCategory::Support, 1, TEXT("SSEAL_DEMO_EXTRA_EFFECT"), 1});

	const FHeroKillLoadoutValidationReport V1Report = FHeroKillLoadoutValidator::ValidateAgainstSnapshot(Saved, SnapshotV1, true);
	TestTrue(TEXT("V1 快照下方案完全合法"), V1Report.bValid);
	TestTrue(TEXT("V1 快照下全部印激活无孤儿"), V1Report.BindingDiagnostics.IsEmpty());
	if (!TestTrue(TEXT("保存方案至 SQLite"), Service.SaveLoadout(Saved).bSuccess)) return false;

	// 模拟静态数据演化：删除主印、把辅印 0 最高等级压低到 2 级、且给辅印 0/1 设置相同互斥组。
	FHeroKillGameDataSnapshot SnapshotV2 = SnapshotV1;
	SnapshotV2.MainSealsById.Remove(TEXT("MSEAL_DEMO_AEGIS"));
	if (FHeroKillSupportSealDefinition* ProbBoost = SnapshotV2.SupportSealsById.Find(TEXT("SSEAL_DEMO_PROB_BOOST")))
	{
		ProbBoost->Levels.SetNum(2);
		ProbBoost->MaxLevel = 2;
		ProbBoost->ExclusiveGroup = TEXT("MUTEX_V2");
	}
	if (FHeroKillSupportSealDefinition* ExtraEff = SnapshotV2.SupportSealsById.Find(TEXT("SSEAL_DEMO_EXTRA_EFFECT")))
	{
		ExtraEff->ExclusiveGroup = TEXT("MUTEX_V2");
	}

	FHeroKillSavedLoadout ReadBack;
	FHeroKillLoadoutValidationReport StaleReport;
	if (!TestTrue(TEXT("读取旧方案并重校验"), Service.LoadLoadout(20001, &SnapshotV2, ReadBack, StaleReport).bSuccess)) return false;

	TestFalse(TEXT("静态数据删改后应判定方案失效"), StaleReport.bValid);
	TestTrue(TEXT("英雄依然有效"), StaleReport.bHeroValid);
	TestEqual(TEXT("原方案 3 个槽位必须完整保留供用户修复"), ReadBack.Slots.Num(), 3);
	TestEqual(TEXT("保留原主槽 SealId"), ReadBack.Slots[0].SealId, FString(TEXT("MSEAL_DEMO_AEGIS")));

	const FHeroKillLoadoutSlotIssue* MainIssue = StaleReport.SlotIssues.FindByPredicate([](const FHeroKillLoadoutSlotIssue& Item)
	{
		return Item.Slot.Category == EHeroKillSealCategory::Main && Item.Slot.SlotIndex == 0;
	});
	const FHeroKillLoadoutSlotIssue* Support0Issue = StaleReport.SlotIssues.FindByPredicate([](const FHeroKillLoadoutSlotIssue& Item)
	{
		return Item.Slot.Category == EHeroKillSealCategory::Support && Item.Slot.SlotIndex == 0;
	});
	TestTrue(TEXT("定位主槽 0 缺失主印"), MainIssue != nullptr && MainIssue->IssueCode == TEXT("MissingSeal"));
	TestTrue(TEXT("定位辅槽 0 等级越界"), Support0Issue != nullptr && Support0Issue->IssueCode == TEXT("InvalidLevel"));

	// 若辅槽 0 调回合法等级 2，再校验应精准指出辅槽 1 与辅槽 0 互斥冲突。
	ReadBack.Slots[1].Level = 2;
	const FHeroKillLoadoutValidationReport MutexReport = FHeroKillLoadoutValidator::ValidateAgainstSnapshot(ReadBack, SnapshotV2, false);
	const FHeroKillLoadoutSlotIssue* Support1Mutex = MutexReport.SlotIssues.FindByPredicate([](const FHeroKillLoadoutSlotIssue& Item)
	{
		return Item.Slot.Category == EHeroKillSealCategory::Support && Item.Slot.SlotIndex == 1;
	});
	TestTrue(TEXT("定位辅槽 1 互斥冲突"), Support1Mutex != nullptr && Support1Mutex->IssueCode == TEXT("ExclusiveGroupConflict"));
	TestTrue(TEXT("互斥冲突应回指辅槽 0"), Support1Mutex != nullptr && Support1Mutex->ConflictingSlot.IsSet() && Support1Mutex->ConflictingSlot->SlotIndex == 0);

	// 另验证英雄被删除/禁用时保留全部信息并准确报错。
	FHeroKillGameDataSnapshot SnapshotNoHero = SnapshotV1;
	SnapshotNoHero.HeroesById.Remove(TEXT("HERO_DEMO_VANGUARD"));
	const FHeroKillLoadoutValidationReport MissingHeroReport = FHeroKillLoadoutValidator::ValidateAgainstSnapshot(Saved, SnapshotNoHero, false);
	TestFalse(TEXT("英雄删除时应判失效"), MissingHeroReport.bHeroValid);
	TestEqual(TEXT("英雄删除错误码"), MissingHeroReport.HeroIssueCode, FString(TEXT("MissingHero")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS26ManifestLoadoutRegressionTest,
	"HeroKill.S26.Loadout.ManifestSealsConflictsAndCombos",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS26ManifestLoadoutRegressionTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS26LoadoutTestInternal;

	FHeroKillGameDataStore Store;
	const FHeroKillDataLoadResult DemoLoad = Store.ReloadDefaultDemoBatch();
	if (!TestTrue(TEXT("加载四类默认清单快照"), DemoLoad.bSuccess && DemoLoad.Snapshot.IsValid())) return false;

	FHeroKillGameDataSnapshot Snapshot = MakeSlotEnabledDemoSnapshot(*DemoLoad.Snapshot);
	TestTrue(TEXT("主印清单非空"), Snapshot.MainSealsById.Num() >= 1);
	TestTrue(TEXT("辅印清单覆盖 4 枚样例"), Snapshot.SupportSealsById.Num() >= 4);

	// 1. 逐印核验当前版全部主印与辅印：合法等级、越界等级、错槽、英雄适用限制。
	for (const auto& Pair : Snapshot.MainSealsById)
	{
		const FHeroKillMainSealDefinition& Seal = Pair.Value;
		const FString ApplicableHero = Seal.ApplicableHeroIds.IsEmpty() ? FString(TEXT("HERO_DEMO_VANGUARD")) : Seal.ApplicableHeroIds[0];

		FHeroKillSavedLoadout ValidMain;
		ValidMain.LoadoutId = 1;
		ValidMain.Name = TEXT("逐印合法");
		ValidMain.HeroId = ApplicableHero;
		ValidMain.Slots.Add({EHeroKillSealCategory::Main, 0, Seal.SealId, Seal.MaxLevel});
		TestTrue(FString::Printf(TEXT("主印 %s 最高等级应通过"), *Seal.SealId),
			FHeroKillLoadoutValidator::ValidateAgainstSnapshot(ValidMain, Snapshot, false).bValid);

		FHeroKillSavedLoadout OverLevel = ValidMain;
		OverLevel.Slots[0].Level = Seal.MaxLevel + 1;
		const FHeroKillLoadoutValidationReport OverRep = FHeroKillLoadoutValidator::ValidateAgainstSnapshot(OverLevel, Snapshot, false);
		TestTrue(FString::Printf(TEXT("主印 %s 越界等级应定位 InvalidLevel"), *Seal.SealId),
			!OverRep.bValid && OverRep.SlotIssues.Num() == 1 && OverRep.SlotIssues[0].IssueCode == TEXT("InvalidLevel"));

		FHeroKillSavedLoadout WrongCat = ValidMain;
		WrongCat.Slots[0].Category = EHeroKillSealCategory::Support;
		const FHeroKillLoadoutValidationReport CatRep = FHeroKillLoadoutValidator::ValidateAgainstSnapshot(WrongCat, Snapshot, false);
		TestTrue(FString::Printf(TEXT("主印 %s 错放辅槽应定位 SealCategoryMismatch"), *Seal.SealId),
			!CatRep.bValid && CatRep.SlotIssues.Num() == 1 && CatRep.SlotIssues[0].IssueCode == TEXT("SealCategoryMismatch"));

		if (!Seal.ApplicableHeroIds.IsEmpty() && !Seal.ApplicableHeroIds.Contains(TEXT("HERO_DEMO_STRATEGIST")))
		{
			FHeroKillSavedLoadout WrongHero = ValidMain;
			WrongHero.HeroId = TEXT("HERO_DEMO_STRATEGIST");
			const FHeroKillLoadoutValidationReport HeroRep = FHeroKillLoadoutValidator::ValidateAgainstSnapshot(WrongHero, Snapshot, false);
			TestTrue(FString::Printf(TEXT("主印 %s 非适用英雄应定位 HeroNotApplicable"), *Seal.SealId),
				!HeroRep.bValid && HeroRep.SlotIssues.Num() == 1 && HeroRep.SlotIssues[0].IssueCode == TEXT("HeroNotApplicable"));
		}
	}

	for (const auto& Pair : Snapshot.SupportSealsById)
	{
		const FHeroKillSupportSealDefinition& Seal = Pair.Value;
		FHeroKillSavedLoadout ValidSupport;
		ValidSupport.LoadoutId = 2;
		ValidSupport.Name = TEXT("逐辅印合法");
		ValidSupport.HeroId = TEXT("HERO_DEMO_VANGUARD");
		ValidSupport.Slots.Add({EHeroKillSealCategory::Support, 0, Seal.SealId, Seal.MaxLevel});
		TestTrue(FString::Printf(TEXT("辅印 %s 最高等级应通过结构校验"), *Seal.SealId),
			FHeroKillLoadoutValidator::ValidateAgainstSnapshot(ValidSupport, Snapshot, false).bValid);

		FHeroKillSavedLoadout ZeroLevel = ValidSupport;
		ZeroLevel.Slots[0].Level = 0;
		const FHeroKillLoadoutValidationReport ZeroRep = FHeroKillLoadoutValidator::ValidateAgainstSnapshot(ZeroLevel, Snapshot, false);
		TestTrue(FString::Printf(TEXT("辅印 %s 零级应定位 InvalidLevel"), *Seal.SealId),
			!ZeroRep.bValid && ZeroRep.SlotIssues.Num() == 1 && ZeroRep.SlotIssues[0].IssueCode == TEXT("InvalidLevel"));

		FHeroKillSavedLoadout WrongSlot = ValidSupport;
		WrongSlot.Slots[0].Category = EHeroKillSealCategory::Main;
		const FHeroKillLoadoutValidationReport WrongRep = FHeroKillLoadoutValidator::ValidateAgainstSnapshot(WrongSlot, Snapshot, false);
		TestTrue(FString::Printf(TEXT("辅印 %s 错放主槽应定位 SealCategoryMismatch"), *Seal.SealId),
			!WrongRep.bValid && WrongRep.SlotIssues.Num() == 1 && WrongRep.SlotIssues[0].IssueCode == TEXT("SealCategoryMismatch"));
	}

	// 2. 逐条冲突规则验证：互斥组、同名 Reject/Merge/Independent、容量溢出。
	{
		FHeroKillSavedLoadout RejectDup;
		RejectDup.LoadoutId = 3;
		RejectDup.Name = TEXT("同名拒绝");
		RejectDup.HeroId = TEXT("HERO_DEMO_VANGUARD");
		RejectDup.Slots.Add({EHeroKillSealCategory::Support, 0, TEXT("SSEAL_DEMO_PROB_BOOST"), 1});
		RejectDup.Slots.Add({EHeroKillSealCategory::Support, 1, TEXT("SSEAL_DEMO_PROB_BOOST"), 2});
		const FHeroKillLoadoutValidationReport DupRep = FHeroKillLoadoutValidator::ValidateAgainstSnapshot(RejectDup, Snapshot, false);
		TestTrue(TEXT("同名 Reject 策略应拒绝重复辅印"),
			!DupRep.bValid && DupRep.SlotIssues.Num() == 1 && DupRep.SlotIssues[0].IssueCode == TEXT("DuplicatePolicyConflict"));

		FHeroKillGameDataSnapshot PolicySnap = Snapshot;
		PolicySnap.SupportSealsById.FindChecked(TEXT("SSEAL_DEMO_PROB_BOOST")).DuplicatePolicy = EHeroKillSameNameConflictPolicy::Merge;
		TestTrue(TEXT("同名 Merge 策略允许同印装入两槽"),
			FHeroKillLoadoutValidator::ValidateAgainstSnapshot(RejectDup, PolicySnap, false).bValid);

		PolicySnap.SupportSealsById.FindChecked(TEXT("SSEAL_DEMO_PROB_BOOST")).DuplicatePolicy = EHeroKillSameNameConflictPolicy::Independent;
		TestTrue(TEXT("同名 Independent 策略允许同印装入两槽"),
			FHeroKillLoadoutValidator::ValidateAgainstSnapshot(RejectDup, PolicySnap, false).bValid);

		FHeroKillSavedLoadout OverCapacity;
		OverCapacity.LoadoutId = 4;
		OverCapacity.Name = TEXT("超槽");
		OverCapacity.HeroId = TEXT("HERO_DEMO_VANGUARD");
		OverCapacity.Slots.Add({EHeroKillSealCategory::Support, 2, TEXT("SSEAL_DEMO_PROB_BOOST"), 1});
		const FHeroKillLoadoutValidationReport CapRep = FHeroKillLoadoutValidator::ValidateAgainstSnapshot(OverCapacity, Snapshot, false);
		TestTrue(TEXT("超容量槽位应定位 SlotOutOfRange"),
			!CapRep.bValid && CapRep.SlotIssues.Num() == 1 && CapRep.SlotIssues[0].IssueCode == TEXT("SlotOutOfRange"));
	}

	// 3. 重点组合：持久化 → 重启回读 → 绑定诊断 → 入局开局校验。
	FScopedLoadoutTempDir TempDir(TEXT("ManifestCombos"));
	FHeroKillStorageOptions Options;
	Options.StorageRootDir = TempDir.DirPath;

	const FHeroKillSavedLoadout VanguardCombo = {
		30001, TEXT("先锋护盾增率追摸流"), TEXT("HERO_DEMO_VANGUARD"), Snapshot.ContentVersion,
		{
			{EHeroKillSealCategory::Main, 0, TEXT("MSEAL_DEMO_AEGIS"), 3},
			{EHeroKillSealCategory::Support, 0, TEXT("SSEAL_DEMO_PROB_BOOST"), 2},
			{EHeroKillSealCategory::Support, 1, TEXT("SSEAL_DEMO_EXTRA_EFFECT"), 1}
		}
	};
	const FHeroKillSavedLoadout VanguardOrphanCombo = {
		30002, TEXT("先锋孤儿辅印组合"), TEXT("HERO_DEMO_VANGUARD"), Snapshot.ContentVersion,
		{
			{EHeroKillSealCategory::Support, 0, TEXT("SSEAL_DEMO_VALUE_BOOST"), 1}
		}
	};
	const FHeroKillSavedLoadout StrategistCombo = {
		30003, TEXT("谋士蓄势双修流"), TEXT("HERO_DEMO_STRATEGIST"), Snapshot.ContentVersion,
		{
			{EHeroKillSealCategory::Support, 0, TEXT("SSEAL_DEMO_VALUE_BOOST"), 3},
			{EHeroKillSealCategory::Support, 1, TEXT("SSEAL_DEMO_LIMIT_BOOST"), 2}
		}
	};

	{
		FHeroKillStorageService Writer;
		if (!TestTrue(TEXT("打开组合回归库"), Writer.OpenOrInitialize(Options).bSuccess)) return false;
		TestTrue(TEXT("保存先锋全激活组合"), Writer.SaveLoadout(VanguardCombo).bSuccess);
		TestTrue(TEXT("保存先锋孤儿组合"), Writer.SaveLoadout(VanguardOrphanCombo).bSuccess);
		TestTrue(TEXT("保存谋士全激活组合"), Writer.SaveLoadout(StrategistCombo).bSuccess);
		Writer.Close();
	}

	{
		FHeroKillStorageService Reader;
		if (!TestTrue(TEXT("重启回读组合库"), Reader.OpenOrInitialize(Options).bSuccess)) return false;

		TArray<FHeroKillSavedLoadout> AllLoadouts;
		TestTrue(TEXT("列出全部已存组合"), Reader.ListLoadouts(AllLoadouts).bSuccess);
		TestEqual(TEXT("应回读 3 套重点组合"), AllLoadouts.Num(), 3);

		FHeroKillSavedLoadout Loaded;
		FHeroKillLoadoutValidationReport Report;

		TestTrue(TEXT("回读先锋组合"), Reader.LoadLoadout(30001, &Snapshot, Loaded, Report).bSuccess);
		TestTrue(TEXT("先锋组合结构合法"), Report.bValid);
		TestTrue(TEXT("先锋组合全部辅印应激活"), Report.BindingDiagnostics.IsEmpty());
		FHKBattleFlowKernel Battle1;
		FString Err;
		TestTrue(TEXT("先锋组合可直接开局"), Battle1.TryStart(MakeKernelConfigFromSnapshot(Snapshot, Loaded), Err));
		TestTrue(TEXT("先锋组合新内核绑定诊断为空"), Battle1.GetSeatLoadoutDiagnostics(0).IsEmpty());

		TestTrue(TEXT("回读先锋孤儿组合"), Reader.LoadLoadout(30002, &Snapshot, Loaded, Report).bSuccess);
		TestTrue(TEXT("孤儿辅印允许保存并结构合法"), Report.bValid);
		TestEqual(TEXT("孤儿辅印应输出 1 条 Inactive 诊断"), Report.BindingDiagnostics.Num(), 1);
		if (Report.BindingDiagnostics.Num() == 1)
		{
			TestEqual(TEXT("诊断状态应为 Inactive: TargetSkillMissing"), Report.BindingDiagnostics[0].Reason, FString(TEXT("Inactive: TargetSkillMissing")));
			TestEqual(TEXT("诊断目标应为 SKILL_DEMO_ONCE_DRAW"), Report.BindingDiagnostics[0].Target, FString(TEXT("SKILL_DEMO_ONCE_DRAW")));
		}

		TestTrue(TEXT("回读谋士组合"), Reader.LoadLoadout(30003, &Snapshot, Loaded, Report).bSuccess);
		TestTrue(TEXT("谋士组合结构合法"), Report.bValid);
		TestTrue(TEXT("谋士组合全部辅印应激活"), Report.BindingDiagnostics.IsEmpty());
		FHKBattleFlowKernel Battle2;
		TestTrue(TEXT("谋士组合可直接开局"), Battle2.TryStart(MakeKernelConfigFromSnapshot(Snapshot, Loaded), Err));
		TestTrue(TEXT("谋士组合新内核绑定诊断为空"), Battle2.GetSeatLoadoutDiagnostics(0).IsEmpty());
	}

	return true;
}
