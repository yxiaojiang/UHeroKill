// 版权与工程归属：HeroKill
// 职责：覆盖 Step 26 SQLiteCore V1 全表一次建齐、重启回读、只读路径、锁冲突重试、高版本拒绝与坏库备份恢复回归。
// 依赖：HeroKillData 存储服务与 SQLiteCore（仅用于测试模拟第二连接锁与篡改场景）。
// 生命周期边界：所有测试均在 Saved/TempS26Tests 下创建独立隔离目录并清理，绝不污染真实 %LOCALAPPDATA%\HeroKill\。

#include "Misc/AutomationTest.h"

#include "Async/Async.h"
#include "HAL/Event.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "SQLiteDatabase.h"
#include "Storage/HeroKillStorageService.h"

namespace HeroKillS26StorageTestInternal
{
	struct FScopedTempStorageDir
	{
		FString DirPath;

		explicit FScopedTempStorageDir(const TCHAR* Tag)
		{
			DirPath = FPaths::ConvertRelativePathToFull(
				FPaths::Combine(
					FPaths::ProjectSavedDir(),
					TEXT("TempS26Tests"),
					FString::Printf(TEXT("%s_%s"), Tag, *FGuid::NewGuid().ToString(EGuidFormats::Digits))));
			IFileManager::Get().MakeDirectory(*DirPath, true);
		}

		~FScopedTempStorageDir()
		{
			// 递归清理前先解除只读属性，避免只读测试残留文件无法删除。
			TArray<FString> Files;
			IFileManager::Get().FindFilesRecursive(Files, *DirPath, TEXT("*"), true, false);
			IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
			for (const FString& File : Files)
			{
				PlatformFile.SetReadOnly(*File, false);
			}
			IFileManager::Get().DeleteDirectory(*DirPath, false, true);
		}
	};

	FHeroKillStorageOptions MakeTestOptions(const FString& RootDir, int32 RetryCount = 4, int32 BaseDelayMs = 10)
	{
		FHeroKillStorageOptions Options;
		Options.StorageRootDir = RootDir;
		Options.LockRetryCount = RetryCount;
		Options.LockRetryBaseDelayMs = BaseDelayMs;
		Options.bAutoBackupOnWrite = true;
		return Options;
	}

	FHeroKillSavedLoadout MakeSampleLoadout(int64 Id, const FString& Name, const FString& HeroId)
	{
		FHeroKillSavedLoadout Loadout;
		Loadout.LoadoutId = Id;
		Loadout.Name = Name;
		Loadout.HeroId = HeroId;
		Loadout.ContentVersion = TEXT("0.1.0-demo");
		Loadout.Slots.Add({EHeroKillSealCategory::Main, 0, TEXT("MSEAL_DEMO_AEGIS"), 2});
		Loadout.Slots.Add({EHeroKillSealCategory::Support, 0, TEXT("SSEAL_DEMO_PROB_BOOST"), 1});
		Loadout.Slots.Add({EHeroKillSealCategory::Support, 1, TEXT("SSEAL_DEMO_EXTRA_EFFECT"), 3});
		return Loadout;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS26SchemaRestartAndConstraintsTest,
	"HeroKill.S26.Storage.SchemaRestartAndConstraints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS26SchemaRestartAndConstraintsTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS26StorageTestInternal;
	FScopedTempStorageDir TempDir(TEXT("SchemaRestart"));

	{
		FHeroKillStorageService Service;
		const FHeroKillStorageResult InitRes = Service.OpenOrInitialize(MakeTestOptions(TempDir.DirPath));
		if (!TestTrue(TEXT("首次初始化应成功"), InitRes.bSuccess)) return false;

		const FHeroKillStoragePaths& Paths = Service.GetPaths();
		TestTrue(TEXT("自动创建 Logs 目录"), IFileManager::Get().DirectoryExists(*Paths.LogsDir));
		TestTrue(TEXT("自动创建 Backups 目录"), IFileManager::Get().DirectoryExists(*Paths.BackupsDir));
		TestTrue(TEXT("生成主库 player.db"), IFileManager::Get().FileExists(*Paths.DatabasePath));
		TestTrue(TEXT("生成一致性备份文件"), IFileManager::Get().FileExists(*Paths.LatestBackupPath));

		FHeroKillStorageSnapshotInfo Info;
		const FHeroKillStorageResult InfoRes = Service.GetSnapshotInfo(Info);
		if (!TestTrue(TEXT("查询库结构信息应成功"), InfoRes.bSuccess)) return false;
		TestEqual(TEXT("SchemaVersion 应等于当前支持版本"), Info.SchemaVersion, FHeroKillStorageService::SupportedSchemaVersion);
		TestEqual(TEXT("默认档案应为 default"), Info.DefaultProfileId, FString(TEXT("default")));

		const TArray<FString> ExpectedTables = {
			TEXT("SchemaVersions"), TEXT("PlayerProfiles"), TEXT("GameSettings"),
			TEXT("HeroLoadouts"), TEXT("LoadoutSeals"), TEXT("CustomDecks"),
			TEXT("CustomDeckCards"), TEXT("BattleRecords"), TEXT("BattleActions"),
			TEXT("SkillStatistics")
		};
		for (const FString& Table : ExpectedTables)
		{
			TestTrue(FString::Printf(TEXT("V1 全量表应包含 %s"), *Table), Info.ExistingTables.Contains(Table));
		}

		// 验证同一方案重复槽位触发唯一约束回滚，不会写入脏数据。
		FHeroKillSavedLoadout DuplicateSlotLoadout = MakeSampleLoadout(10001, TEXT("冲突测试"), TEXT("HERO_DEMO_VANGUARD"));
		DuplicateSlotLoadout.Slots.Add({EHeroKillSealCategory::Support, 0, TEXT("SSEAL_DEMO_LIMIT_BOOST"), 1});
		const FHeroKillStorageResult DupRes = Service.SaveLoadout(DuplicateSlotLoadout);
		TestFalse(TEXT("LoadoutSeals (LoadoutId, SlotIndex) 唯一约束应拦截重复槽位"), DupRes.bSuccess);

		const FHeroKillSavedLoadout ValidLoadout = MakeSampleLoadout(10001, TEXT("摸牌流"), TEXT("HERO_DEMO_VANGUARD"));
		if (!TestTrue(TEXT("保存合法配装应成功"), Service.SaveLoadout(ValidLoadout).bSuccess)) return false;
		if (!TestTrue(TEXT("保存设置应成功"), Service.SaveSetting(TEXT("DebugView"), TEXT("true")).bSuccess)) return false;
		Service.Close();

		// 通过第二连接核验 BattleRecords(BattleId) 与 BattleActions(BattleId, ActionSeq) 唯一约束。
		FSQLiteDatabase VerifyDb;
		if (!TestTrue(TEXT("测试打开已建库"), VerifyDb.Open(*Paths.DatabasePath, ESQLiteDatabaseOpenMode::ReadWrite))) return false;
		TestTrue(TEXT("插入首条对局记录"), VerifyDb.Execute(
			TEXT("INSERT INTO BattleRecords (BattleId, RuleSetId, ContentVersion, AlgorithmVersion, BattleSeed, Outcome, TotalRounds, WinnerSeat, Seat0HeroId, Seat1HeroId, LoadoutId, CreatedAt) "
				"VALUES (777, 'R1', '0.1.0', '1.0', 123, 'Seat0Win', 5, 0, 'H0', 'H1', 10001, '2026-12-17T00:00:00Z');")));
		TestFalse(TEXT("BattleId 唯一约束应拒绝重复对局"), VerifyDb.Execute(
			TEXT("INSERT INTO BattleRecords (BattleId, RuleSetId, ContentVersion, AlgorithmVersion, BattleSeed, Outcome, TotalRounds, WinnerSeat, Seat0HeroId, Seat1HeroId, LoadoutId, CreatedAt) "
				"VALUES (777, 'R1', '0.1.0', '1.0', 123, 'Seat0Win', 5, 0, 'H0', 'H1', 10001, '2026-12-17T00:00:00Z');")));
		TestTrue(TEXT("插入首条操作序号"), VerifyDb.Execute(
			TEXT("INSERT INTO BattleActions (BattleId, ActionSeq, ActorSeat, ActionType, PayloadJson, ResultCode) "
				"VALUES (777, 1, 0, 'PlayCard', '{}', 'Ok');")));
		TestFalse(TEXT("(BattleId, ActionSeq) 唯一约束应拒绝重复操作"), VerifyDb.Execute(
			TEXT("INSERT INTO BattleActions (BattleId, ActionSeq, ActorSeat, ActionType, PayloadJson, ResultCode) "
				"VALUES (777, 1, 0, 'PlayCard', '{}', 'Ok');")));
		// 验证 SkillStatistics 主键包含 SkillLevel 维度：同来源同阈值不同等级可共存，完整五元键重复被拒。
		TestTrue(TEXT("插入 SkillStatistics 等级 1 分组"), VerifyDb.Execute(
			TEXT("INSERT INTO SkillStatistics (BattleId, SourceKey, SourceId, SkillLevel, EvalUnit, FinalThresholdBp, TotalEvents) "
				"VALUES (777, 'Main:0:MSEAL_DEMO_AEGIS', 'SKILL_DEMO_SEAL_GRANTED_SHIELD', 1, 'PerEvent', 5000, 3);")));
		TestTrue(TEXT("插入 SkillStatistics 同来源同阈值等级 2 分组应允许共存"), VerifyDb.Execute(
			TEXT("INSERT INTO SkillStatistics (BattleId, SourceKey, SourceId, SkillLevel, EvalUnit, FinalThresholdBp, TotalEvents) "
				"VALUES (777, 'Main:0:MSEAL_DEMO_AEGIS', 'SKILL_DEMO_SEAL_GRANTED_SHIELD', 2, 'PerEvent', 5000, 4);")));
		TestFalse(TEXT("SkillStatistics 完整主键重复应被拒绝"), VerifyDb.Execute(
			TEXT("INSERT INTO SkillStatistics (BattleId, SourceKey, SourceId, SkillLevel, EvalUnit, FinalThresholdBp, TotalEvents) "
				"VALUES (777, 'Main:0:MSEAL_DEMO_AEGIS', 'SKILL_DEMO_SEAL_GRANTED_SHIELD', 1, 'PerEvent', 5000, 9);")));
		VerifyDb.Close();
	}

	// 模拟进程重启后重新打开并完整回读。
	{
		FHeroKillStorageService Restarted;
		if (!TestTrue(TEXT("重启后重新打开应成功"), Restarted.OpenOrInitialize(MakeTestOptions(TempDir.DirPath)).bSuccess)) return false;

		FHeroKillSavedLoadout Loaded;
		FHeroKillLoadoutValidationReport IgnoredReport;
		const FHeroKillStorageResult LoadRes = Restarted.LoadLoadout(10001, nullptr, Loaded, IgnoredReport);
		if (!TestTrue(TEXT("重启后应能回读配装"), LoadRes.bSuccess)) return false;
		TestEqual(TEXT("配装名称一致"), Loaded.Name, FString(TEXT("摸牌流")));
		TestEqual(TEXT("英雄 ID 一致"), Loaded.HeroId, FString(TEXT("HERO_DEMO_VANGUARD")));
		TestEqual(TEXT("印槽数量一致"), Loaded.Slots.Num(), 3);
		TestEqual(TEXT("主槽 0 一致"), Loaded.Slots[0].SealId, FString(TEXT("MSEAL_DEMO_AEGIS")));
		TestEqual(TEXT("主槽 0 等级一致"), Loaded.Slots[0].Level, 2);
		TestEqual(TEXT("辅槽 1 一致"), Loaded.Slots[2].SealId, FString(TEXT("SSEAL_DEMO_EXTRA_EFFECT")));
		TestEqual(TEXT("辅槽 1 等级一致"), Loaded.Slots[2].Level, 3);

		FString SettingValue;
		TestTrue(TEXT("重启后应能回读设置"), Restarted.LoadSetting(TEXT("DebugView"), SettingValue).bSuccess);
		TestEqual(TEXT("设置值一致"), SettingValue, FString(TEXT("true")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS26FaultProtectionTest,
	"HeroKill.S26.Storage.UnwritableLockRetryAndHigherVersion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS26FaultProtectionTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS26StorageTestInternal;

	// 1. 被普通文件占用的非法目录路径应返回明确错误。
	{
		FScopedTempStorageDir BlockedTemp(TEXT("BlockedPath"));
		const FString BlockingFile = FPaths::Combine(BlockedTemp.DirPath, TEXT("not_a_dir"));
		FFileHelper::SaveStringToFile(TEXT("occupied"), *BlockingFile);

		FHeroKillStorageService BlockedService;
		const FHeroKillStorageResult BlockedRes = BlockedService.OpenOrInitialize(MakeTestOptions(BlockingFile));
		TestFalse(TEXT("文件占用目录路径应拒绝初始化"), BlockedRes.bSuccess);
		TestEqual(TEXT("应返回目录创建失败错误码"), BlockedRes.ErrorCode, EHeroKillStorageErrorCode::DirectoryCreateFailed);
		TestTrue(TEXT("错误消息应包含目标路径"), BlockedRes.Message.Contains(BlockingFile));
	}

	// 2. 只读主库拦截写操作且保留内存中未保存编辑及旧方案。
	FScopedTempStorageDir TempDir(TEXT("FaultProtection"));
	FString DbPath;
	{
		FHeroKillStorageService Service;
		if (!TestTrue(TEXT("初始化主库"), Service.OpenOrInitialize(MakeTestOptions(TempDir.DirPath, 3, 10)).bSuccess)) return false;
		DbPath = Service.GetPaths().DatabasePath;
		if (!TestTrue(TEXT("保存基准方案"), Service.SaveLoadout(MakeSampleLoadout(10002, TEXT("旧方案"), TEXT("HERO_DEMO_VANGUARD"))).bSuccess)) return false;

		IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
		PlatformFile.SetReadOnly(*DbPath, true);

		FHeroKillSavedLoadout UnsavedEdit = MakeSampleLoadout(10002, TEXT("内存中未保存的新名称"), TEXT("HERO_DEMO_STRATEGIST"));
		const FHeroKillStorageResult ReadOnlyRes = Service.SaveLoadout(UnsavedEdit);
		TestFalse(TEXT("只读库应拒绝保存并严禁伪报成功"), ReadOnlyRes.bSuccess);
		TestEqual(TEXT("只读错误码应为 PathNotWritable"), ReadOnlyRes.ErrorCode, EHeroKillStorageErrorCode::PathNotWritable);
		TestTrue(TEXT("错误消息应指明受影响路径"), ReadOnlyRes.Message.Contains(DbPath));
		TestEqual(TEXT("内存中未保存编辑保持原样"), UnsavedEdit.Name, FString(TEXT("内存中未保存的新名称")));

		PlatformFile.SetReadOnly(*DbPath, false);

		FHeroKillSavedLoadout IntactLoadout;
		FHeroKillLoadoutValidationReport IgnoredReport;
		TestTrue(TEXT("读取原有旧方案"), Service.LoadLoadout(10002, nullptr, IntactLoadout, IgnoredReport).bSuccess);
		TestEqual(TEXT("旧方案未被只读失败破坏"), IntactLoadout.Name, FString(TEXT("旧方案")));
	}

	// 3. 双连接长锁退避失败回滚，以及短锁释放后重试成功。
	{
		FHeroKillStorageService Service;
		if (!TestTrue(TEXT("重开主库测试锁竞争"), Service.OpenOrInitialize(MakeTestOptions(TempDir.DirPath, 3, 10)).bSuccess)) return false;

		// 3a. 持续持锁导致退避耗尽、回滚并保留旧方案。
		{
			FSQLiteDatabase LockerDb;
			if (!TestTrue(TEXT("第二连接打开成功"), LockerDb.Open(*DbPath, ESQLiteDatabaseOpenMode::ReadWrite))) return false;
			if (!TestTrue(TEXT("第二连接获取排他锁"), LockerDb.Execute(TEXT("BEGIN EXCLUSIVE;"))))
			{
				LockerDb.Close();
				return false;
			}

			const FHeroKillSavedLoadout BlockedEdit = MakeSampleLoadout(10002, TEXT("被锁阻断的新名称"), TEXT("HERO_DEMO_VANGUARD"));
			const FHeroKillStorageResult LockFailRes = Service.SaveLoadout(BlockedEdit);
			TestFalse(TEXT("持续持锁应退避耗尽并失败"), LockFailRes.bSuccess);
			TestEqual(TEXT("错误码应为 LockConflict"), LockFailRes.ErrorCode, EHeroKillStorageErrorCode::LockConflict);
			TestEqual(TEXT("应完整执行 3 次退避重试"), LockFailRes.RetryAttemptsUsed, 3);

			LockerDb.Execute(TEXT("ROLLBACK;"));
			LockerDb.Close();

			FHeroKillSavedLoadout AfterRollback;
			FHeroKillLoadoutValidationReport IgnoredReport;
			TestTrue(TEXT("锁失败后旧方案依然完整可读"), Service.LoadLoadout(10002, nullptr, AfterRollback, IgnoredReport).bSuccess);
			TestEqual(TEXT("旧方案名称保持不变"), AfterRollback.Name, FString(TEXT("旧方案")));
		}

		// 3b. 短锁在退避窗口内释放，有限次重试应最终成功。
		{
			FEvent* LockAcquiredEvent = FPlatformProcess::GetSynchEventFromPool(true);
			TFuture<void> LockerFuture = Async(EAsyncExecution::Thread, [&DbPath, LockAcquiredEvent]()
			{
				FSQLiteDatabase ShortLocker;
				if (ShortLocker.Open(*DbPath, ESQLiteDatabaseOpenMode::ReadWrite))
				{
					if (ShortLocker.Execute(TEXT("BEGIN EXCLUSIVE;")))
					{
						LockAcquiredEvent->Trigger();
						FPlatformProcess::Sleep(0.045f);
						ShortLocker.Execute(TEXT("COMMIT;"));
					}
					else
					{
						LockAcquiredEvent->Trigger();
					}
					ShortLocker.Close();
				}
				else
				{
					LockAcquiredEvent->Trigger();
				}
			});

			LockAcquiredEvent->Wait(2000);
			FPlatformProcess::ReturnSynchEventToPool(LockAcquiredEvent);

			const FHeroKillSavedLoadout RetrySuccessEdit = MakeSampleLoadout(10002, TEXT("短锁释放后保存成功"), TEXT("HERO_DEMO_VANGUARD"));
			const FHeroKillStorageResult RetryOkRes = Service.SaveLoadout(RetrySuccessEdit);
			LockerFuture.Wait();

			TestTrue(TEXT("短锁释放后有限重试应成功"), RetryOkRes.bSuccess);
			TestTrue(TEXT("应真实经历至少 1 次锁竞争退避重试"), RetryOkRes.RetryAttemptsUsed >= 1);

			FHeroKillSavedLoadout Reloaded;
			FHeroKillLoadoutValidationReport IgnoredReport;
			TestTrue(TEXT("重试成功后可回读新方案"), Service.LoadLoadout(10002, nullptr, Reloaded, IgnoredReport).bSuccess);
			TestEqual(TEXT("新方案名称已持久化"), Reloaded.Name, FString(TEXT("短锁释放后保存成功")));
		}
		Service.Close();
	}

	// 4. 高于当前版本的 SchemaVersions 必须拒绝写入并严禁自动降级（动态使用 SupportedSchemaVersion + 1）。
	{
		const int32 SupportedVer = FHeroKillStorageService::SupportedSchemaVersion;
		const int32 HigherVer = SupportedVer + 1;
		FSQLiteDatabase UpgradeDb;
		if (!TestTrue(TEXT("打开库注入高版本"), UpgradeDb.Open(*DbPath, ESQLiteDatabaseOpenMode::ReadWrite))) return false;
		TestTrue(TEXT("注入高版本记录"), UpgradeDb.Execute(
			*FString::Printf(TEXT("INSERT INTO SchemaVersions (Version, AppliedAt, Description) VALUES (%d, '2026-12-17T01:00:00Z', 'Future Higher');"), HigherVer)));
		TestTrue(TEXT("同步提高 user_version"), UpgradeDb.SetUserVersion(HigherVer));
		UpgradeDb.Close();

		FHeroKillStorageService OldClient;
		const FHeroKillStorageResult HighVerRes = OldClient.OpenOrInitialize(MakeTestOptions(TempDir.DirPath));
		TestFalse(TEXT("旧程序应拒绝打开高版本库"), HighVerRes.bSuccess);
		TestEqual(TEXT("错误码应为 IncompatibleHigherVersion"), HighVerRes.ErrorCode, EHeroKillStorageErrorCode::IncompatibleHigherVersion);
		TestEqual(TEXT("报告发现的高版本号"), HighVerRes.FoundSchemaVersion, HigherVer);
		TestEqual(TEXT("报告程序支持版本号"), HighVerRes.SupportedSchemaVersion, SupportedVer);

		// 确认高版本未被自动降级覆盖。
		FSQLiteDatabase VerifyV2;
		TestTrue(TEXT("重新只读打开核验未降级"), VerifyV2.Open(*DbPath, ESQLiteDatabaseOpenMode::ReadOnly));
		int32 MaxVer = 0;
		VerifyV2.Execute(TEXT("SELECT MAX(Version) FROM SchemaVersions;"), [&MaxVer](const FSQLitePreparedStatement& Stmt)
		{
			Stmt.GetColumnValueByIndex(0, MaxVer);
			return ESQLitePreparedStatementExecuteRowResult::Stop;
		});
		VerifyV2.Close();
		TestEqual(TEXT("SchemaVersions 未被自动降级"), MaxVer, HigherVer);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS26CorruptRecoveryTest,
	"HeroKill.S26.Storage.CorruptRecoveryAndNoBackupPrompt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS26CorruptRecoveryTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS26StorageTestInternal;
	FScopedTempStorageDir TempDir(TEXT("CorruptRecovery"));

	FString DbPath;
	FString BackupPath;
	{
		FHeroKillStorageService Service;
		if (!TestTrue(TEXT("建库并生成备份"), Service.OpenOrInitialize(MakeTestOptions(TempDir.DirPath)).bSuccess)) return false;
		DbPath = Service.GetPaths().DatabasePath;
		BackupPath = Service.GetPaths().LatestBackupPath;

		const FHeroKillSavedLoadout Saved = MakeSampleLoadout(10086, TEXT("备份保护方案"), TEXT("HERO_DEMO_VANGUARD"));
		if (!TestTrue(TEXT("保存待恢复方案"), Service.SaveLoadout(Saved).bSuccess)) return false;
		Service.Close();
	}

	// 1. 人为截断主库为 0 字节，启动应保留损坏现场并从有效备份自动恢复。
	{
		IFileManager::Get().Delete(*DbPath, false, true);
		FFileHelper::SaveStringToFile(TEXT(""), *DbPath);

		FHeroKillStorageService RecoveredService;
		const FHeroKillStorageResult RecRes = RecoveredService.OpenOrInitialize(MakeTestOptions(TempDir.DirPath));
		if (!TestTrue(TEXT("截断主库后应自动从备份恢复"), RecRes.bSuccess)) return false;
		TestTrue(TEXT("应标记已从备份恢复"), RecRes.bRecoveredFromBackup);
		TestEqual(TEXT("错误码应为 DatabaseCorruptRecovered"), RecRes.ErrorCode, EHeroKillStorageErrorCode::DatabaseCorruptRecovered);
		TestTrue(TEXT("应保留损坏原文件供排查"), !RecRes.PreservedCorruptPath.IsEmpty() && IFileManager::Get().FileExists(*RecRes.PreservedCorruptPath));

		FHeroKillSavedLoadout Restored;
		FHeroKillLoadoutValidationReport IgnoredReport;
		if (!TestTrue(TEXT("恢复后应能完整读取原方案"), RecoveredService.LoadLoadout(10086, nullptr, Restored, IgnoredReport).bSuccess)) return false;
		TestEqual(TEXT("恢复后方案名称一致"), Restored.Name, FString(TEXT("备份保护方案")));
		TestEqual(TEXT("恢复后印槽数量一致"), Restored.Slots.Num(), 3);
		RecoveredService.Close();
	}

	// 2. 人为篡改主库头字节为乱码，同样应保留损坏原文件并从备份恢复。
	{
		const TArray<uint8> Garbage = {'B', 'A', 'D', '_', 'S', 'Q', 'L', 'I', 'T', 'E', '_', 'D', 'A', 'T', 'A'};
		FFileHelper::SaveArrayToFile(Garbage, *DbPath);

		FHeroKillStorageService RecoveredService;
		const FHeroKillStorageResult RecRes = RecoveredService.OpenOrInitialize(MakeTestOptions(TempDir.DirPath));
		if (!TestTrue(TEXT("篡改主库后应自动从备份恢复"), RecRes.bSuccess)) return false;
		TestTrue(TEXT("篡改后恢复标记为 true"), RecRes.bRecoveredFromBackup);
		TestTrue(TEXT("保留的损坏文件应仍含篡改字节"), IFileManager::Get().FileSize(*RecRes.PreservedCorruptPath) == Garbage.Num());
		RecoveredService.Close();
	}

	// 3. 主库与备份同时损坏（无有效备份）时应保留现场并提示另建新档案，随后允许显式重建。
	{
		FFileHelper::SaveStringToFile(TEXT("CORRUPT_MAIN"), *DbPath);
		FFileHelper::SaveStringToFile(TEXT("CORRUPT_BACKUP"), *BackupPath);

		FHeroKillStorageService NoBackupService;
		const FHeroKillStorageResult NoBackupRes = NoBackupService.OpenOrInitialize(MakeTestOptions(TempDir.DirPath));
		TestFalse(TEXT("无有效备份时不得静默成功"), NoBackupRes.bSuccess);
		TestEqual(TEXT("错误码应为 DatabaseCorruptNoBackup"), NoBackupRes.ErrorCode, EHeroKillStorageErrorCode::DatabaseCorruptNoBackup);
		TestTrue(TEXT("应提示另建新档案"), NoBackupRes.Message.Contains(TEXT("另建新档案")));
		TestTrue(TEXT("无有效备份时仍应保留损坏主库现场"), IFileManager::Get().FileExists(*NoBackupRes.PreservedCorruptPath));

		const FHeroKillStorageResult ResetRes = NoBackupService.ResetAndCreateFreshDatabase(MakeTestOptions(TempDir.DirPath));
		TestTrue(TEXT("显式另建新档案后应可重新打开 V1 库"), ResetRes.bSuccess);
		FHeroKillStorageSnapshotInfo FreshInfo;
		TestTrue(TEXT("新档案应具备完整 V1 表"), NoBackupService.GetSnapshotInfo(FreshInfo).bSuccess);
		TestEqual(TEXT("新档案配装数清零"), FreshInfo.LoadoutCount, int64(0));
	}

	return true;
}
