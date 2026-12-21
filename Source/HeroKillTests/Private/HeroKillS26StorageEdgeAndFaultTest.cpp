// 版权与工程归属：HeroKill
// 职责：覆盖 Step 26 第 1 轮复审 S26-R1-01～04 的补充回归（在途高版本写保护、跨重启无备份坏库、备份替换失败保留旧本、锁/ACL/损坏分流与事务中途回滚）。
// 依赖：HeroKillData 存储服务与 SQLiteCore。
// 生命周期边界：所有测试均在 Saved/TempS26EdgeTests 独立隔离目录执行并自动清理，绝不污染真实 %LOCALAPPDATA%\HeroKill\。

#include "Misc/AutomationTest.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "SQLiteDatabase.h"
#include "HeroKillPureV1TestFixture.h"
#include "Storage/HeroKillStorageService.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <AclAPI.h>
#include <AccCtrl.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace HeroKillS26EdgeTestInternal
{
	struct FScopedEdgeTempDir
	{
		FString DirPath;
		explicit FScopedEdgeTempDir(const TCHAR* Tag)
		{
			DirPath = FPaths::ConvertRelativePathToFull(
				FPaths::Combine(
					FPaths::ProjectSavedDir(),
					TEXT("TempS26EdgeTests"),
					FString::Printf(TEXT("%s_%s"), Tag, *FGuid::NewGuid().ToString(EGuidFormats::Digits))));
			IFileManager::Get().MakeDirectory(*DirPath, true);
		}
		~FScopedEdgeTempDir()
		{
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

#if PLATFORM_WINDOWS
	/** 作用域守卫：对指定文件施加当前用户的写拒绝 DACL，析构时恢复原始 DACL。 */
	struct FScopedDenyWriteAcl
	{
		FString TargetPath;
		PSECURITY_DESCRIPTOR OriginalSd = nullptr;
		PACL OriginalDacl = nullptr;
		bool bApplied = false;

		explicit FScopedDenyWriteAcl(const FString& InPath)
			: TargetPath(InPath)
		{
			if (::GetNamedSecurityInfoW(
				*TargetPath, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION,
				nullptr, nullptr, &OriginalDacl, nullptr, &OriginalSd) != ERROR_SUCCESS)
			{
				return;
			}
			EXPLICIT_ACCESSW Ea = {};
			Ea.grfAccessPermissions = FILE_WRITE_DATA | FILE_APPEND_DATA | FILE_WRITE_ATTRIBUTES;
			Ea.grfAccessMode = DENY_ACCESS;
			Ea.grfInheritance = NO_INHERITANCE;
			Ea.Trustee.TrusteeForm = TRUSTEE_IS_NAME;
			Ea.Trustee.TrusteeType = TRUSTEE_IS_USER;
			TCHAR CurrentUser[] = TEXT("CURRENT_USER");
			Ea.Trustee.ptstrName = CurrentUser;

			PACL NewDacl = nullptr;
			if (::SetEntriesInAclW(1, &Ea, OriginalDacl, &NewDacl) == ERROR_SUCCESS)
			{
				if (::SetNamedSecurityInfoW(
					TargetPath.GetCharArray().GetData(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION,
					nullptr, nullptr, NewDacl, nullptr) == ERROR_SUCCESS)
				{
					bApplied = true;
				}
				::LocalFree(NewDacl);
			}
		}

		~FScopedDenyWriteAcl()
		{
			if (bApplied)
			{
				::SetNamedSecurityInfoW(
					TargetPath.GetCharArray().GetData(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION,
					nullptr, nullptr, OriginalDacl, nullptr);
			}
			if (OriginalSd != nullptr)
			{
				::LocalFree(OriginalSd);
			}
		}
	};
#endif

	FHeroKillStorageOptions MakeEdgeOptions(const FString& RootDir, int32 RetryCount = 3, int32 BaseDelayMs = 10)
	{
		FHeroKillStorageOptions Options;
		Options.StorageRootDir = RootDir;
		Options.LockRetryCount = RetryCount;
		Options.LockRetryBaseDelayMs = BaseDelayMs;
		Options.bAutoBackupOnWrite = true;
		return Options;
	}

	FHeroKillSavedLoadout MakeEdgeLoadout(int64 Id, const FString& Name, const FString& HeroId)
	{
		FHeroKillSavedLoadout Loadout;
		Loadout.LoadoutId = Id;
		Loadout.Name = Name;
		Loadout.HeroId = HeroId;
		Loadout.ContentVersion = TEXT("0.1.0-demo");
		Loadout.Slots.Add({EHeroKillSealCategory::Main, 0, TEXT("MSEAL_DEMO_AEGIS"), 1});
		Loadout.Slots.Add({EHeroKillSealCategory::Support, 0, TEXT("SSEAL_DEMO_PROB_BOOST"), 2});
		Loadout.Slots.Add({EHeroKillSealCategory::Support, 1, TEXT("SSEAL_DEMO_EXTRA_EFFECT"), 1});
		return Loadout;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS26ActiveClientHigherVersionGuardTest,
	"HeroKill.S26.Storage.ActiveClientHigherVersionAndResetGuards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS26ActiveClientHigherVersionGuardTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS26EdgeTestInternal;
	FScopedEdgeTempDir TempDir(TEXT("ActiveHighVer"));

	// 1. S26-R1-01：已初始化的旧服务在第二连接升版后，所有写入口与备份都必须在事务内拒绝。
	{
		FHeroKillStorageService OldService;
		if (!TestTrue(TEXT("初始化 V1 服务"), OldService.OpenOrInitialize(MakeEdgeOptions(TempDir.DirPath)).bSuccess)) return false;
		const FString DbPath = OldService.GetPaths().DatabasePath;
		const FString BackupPath = OldService.GetPaths().LatestBackupPath;

		if (!TestTrue(TEXT("保存初始配装"), OldService.SaveLoadout(MakeEdgeLoadout(10101, TEXT("V1保留方案"), TEXT("HERO_DEMO_VANGUARD"))).bSuccess)) return false;
		if (!TestTrue(TEXT("保存初始设置"), OldService.SaveSetting(TEXT("Theme"), TEXT("Dark")).bSuccess)) return false;

		TArray<uint8> BackupBefore;
		TestTrue(TEXT("读取升级前备份快照"), FFileHelper::LoadFileToArray(BackupBefore, *BackupPath));

		const int32 HigherVer = FHeroKillStorageService::SupportedSchemaVersion + 1;
		{
			FSQLiteDatabase Upgrader;
			if (!TestTrue(TEXT("第二连接打开升级库"), Upgrader.Open(*DbPath, ESQLiteDatabaseOpenMode::ReadWrite))) return false;
			TestTrue(TEXT("插入高版本记录"), Upgrader.Execute(
				*FString::Printf(TEXT("INSERT INTO SchemaVersions (Version, AppliedAt, Description) VALUES (%d, '2026-12-17T02:00:00Z', 'Higher');"), HigherVer)));
			TestTrue(TEXT("更新 user_version 为高版本"), Upgrader.SetUserVersion(HigherVer));
			Upgrader.Close();
		}

		const FHeroKillStorageResult SaveSettingRes = OldService.SaveSetting(TEXT("Theme"), TEXT("Light"));
		TestFalse(TEXT("旧服务 SaveSetting 应被事务内版本核查拒绝"), SaveSettingRes.bSuccess);
		TestFalse(TEXT("主库不得提交"), SaveSettingRes.bPrimaryCommitted);
		TestEqual(TEXT("SaveSetting 应返回高版本错误码"), SaveSettingRes.ErrorCode, EHeroKillStorageErrorCode::IncompatibleHigherVersion);
		TestEqual(TEXT("报告发现的高版本"), SaveSettingRes.FoundSchemaVersion, HigherVer);

		const FHeroKillStorageResult SaveLoadoutRes = OldService.SaveLoadout(MakeEdgeLoadout(10101, TEXT("恶意覆盖"), TEXT("HERO_DEMO_STRATEGIST")));
		TestFalse(TEXT("旧服务 SaveLoadout 应被拒绝"), SaveLoadoutRes.bSuccess);
		TestEqual(TEXT("SaveLoadout 应返回高版本错误码"), SaveLoadoutRes.ErrorCode, EHeroKillStorageErrorCode::IncompatibleHigherVersion);

		const FHeroKillStorageResult DelRes = OldService.DeleteLoadout(10101);
		TestFalse(TEXT("旧服务 DeleteLoadout 应被拒绝"), DelRes.bSuccess);
		TestEqual(TEXT("DeleteLoadout 应返回高版本错误码"), DelRes.ErrorCode, EHeroKillStorageErrorCode::IncompatibleHigherVersion);

		const FHeroKillStorageResult BackupRes = OldService.CreateVerifiedBackup();
		TestFalse(TEXT("旧服务 CreateVerifiedBackup 应被拒绝"), BackupRes.bSuccess);
		TestEqual(TEXT("CreateVerifiedBackup 应返回高版本错误码"), BackupRes.ErrorCode, EHeroKillStorageErrorCode::IncompatibleHigherVersion);

		// 核对数据、版本和备份完全未被改写。
		FSQLiteDatabase CheckDb;
		TestTrue(TEXT("核验高版本库只读打开"), CheckDb.Open(*DbPath, ESQLiteDatabaseOpenMode::ReadOnly));
		FString ThemeVal;
		CheckDb.Execute(TEXT("SELECT SettingValue FROM GameSettings WHERE SettingKey = 'Theme';"), [&ThemeVal](const FSQLitePreparedStatement& Stmt)
		{
			Stmt.GetColumnValueByIndex(0, ThemeVal);
			return ESQLitePreparedStatementExecuteRowResult::Stop;
		});
		FString LoadoutName;
		CheckDb.Execute(TEXT("SELECT Name FROM HeroLoadouts WHERE LoadoutId = 10101;"), [&LoadoutName](const FSQLitePreparedStatement& Stmt)
		{
			Stmt.GetColumnValueByIndex(0, LoadoutName);
			return ESQLitePreparedStatementExecuteRowResult::Stop;
		});
		CheckDb.Close();
		TestEqual(TEXT("设置未被旧客户端篡改"), ThemeVal, FString(TEXT("Dark")));
		TestEqual(TEXT("配装未被旧客户端篡改"), LoadoutName, FString(TEXT("V1保留方案")));

		TArray<uint8> BackupAfter;
		TestTrue(TEXT("读取拒绝后备份快照"), FFileHelper::LoadFileToArray(BackupAfter, *BackupPath));
		TestEqual(TEXT("高版本拒绝后备份文件字节未变"), BackupAfter, BackupBefore);
	}

	// 2. S26-R1-02：无备份坏库状态必须跨重启保留，且重置归档失败时不得删除旧档/备份。
	{
		FScopedEdgeTempDir NoBackupTemp(TEXT("NoBackupPersist"));
		FHeroKillStorageService InitSvc;
		if (!TestTrue(TEXT("建库"), InitSvc.OpenOrInitialize(MakeEdgeOptions(NoBackupTemp.DirPath)).bSuccess)) return false;
		const FString DbPath = InitSvc.GetPaths().DatabasePath;
		const FString BackupPath = InitSvc.GetPaths().LatestBackupPath;
		const FString MarkerPath = InitSvc.GetPaths().RecoveryMarkerPath;
		InitSvc.Close();

		FFileHelper::SaveStringToFile(TEXT("CORRUPT_MAIN"), *DbPath);
		FFileHelper::SaveStringToFile(TEXT("CORRUPT_BACKUP"), *BackupPath);

		FHeroKillStorageService FirstRestart;
		const FHeroKillStorageResult FirstRes = FirstRestart.OpenOrInitialize(MakeEdgeOptions(NoBackupTemp.DirPath));
		TestFalse(TEXT("首次启动检测无有效备份应报错"), FirstRes.bSuccess);
		TestEqual(TEXT("首次应报 DatabaseCorruptNoBackup"), FirstRes.ErrorCode, EHeroKillStorageErrorCode::DatabaseCorruptNoBackup);
		TestTrue(TEXT("应写盘跨重启待恢复标记"), IFileManager::Get().FileExists(*MarkerPath));

		// 模拟进程重启后再次普通启动：绝不允许静默创建空 V1 库。
		FHeroKillStorageService SecondRestart;
		const FHeroKillStorageResult SecondRes = SecondRestart.OpenOrInitialize(MakeEdgeOptions(NoBackupTemp.DirPath));
		TestFalse(TEXT("再次普通启动仍必须保持阻断，禁止静默建空库"), SecondRes.bSuccess);
		TestEqual(TEXT("再次普通启动仍报 DatabaseCorruptNoBackup"), SecondRes.ErrorCode, EHeroKillStorageErrorCode::DatabaseCorruptNoBackup);
		TestFalse(TEXT("主库路径不得被静默新建"), IFileManager::Get().FileExists(*DbPath));

		// 验证显式重置若归档旧备份失败（只读/加锁）时停止，不丢旧主库也不丢标记。
		FFileHelper::SaveStringToFile(TEXT("STILL_HERE"), *DbPath);
		FSQLiteDatabase HoldBackup;
		IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
		PlatformFile.SetReadOnly(*BackupPath, true);
		IFileHandle* LockHandle = PlatformFile.OpenRead(*DbPath, false);
		const FHeroKillStorageResult FailReset = SecondRestart.ResetAndCreateFreshDatabase(MakeEdgeOptions(NoBackupTemp.DirPath));
		if (LockHandle != nullptr) delete LockHandle;
		TestFalse(TEXT("归档受阻时重置必须停止"), FailReset.bSuccess);
		TestTrue(TEXT("归档失败时待恢复标记依然保留"), IFileManager::Get().FileExists(*MarkerPath));
		TestTrue(TEXT("归档失败时旧备份依然保留"), IFileManager::Get().FileExists(*BackupPath));
		PlatformFile.SetReadOnly(*BackupPath, false);

		const FHeroKillStorageResult OkReset = SecondRestart.ResetAndCreateFreshDatabase(MakeEdgeOptions(NoBackupTemp.DirPath));
		TestTrue(TEXT("显式确认重置应成功"), OkReset.bSuccess);
		TestFalse(TEXT("重置成功后清理待恢复标记"), IFileManager::Get().FileExists(*MarkerPath));
	}

	// 3. S26-R1-02 独立反例 A：健康主库 + 只读旧备份调用重置失败时，活动主库必须留在原位且普通重启可回读原设置。
	{
		FScopedEdgeTempDir HealthyResetTemp(TEXT("HealthyResetReadOnlyBackup"));
		FHeroKillStorageService HealthySvc;
		if (!TestTrue(TEXT("初始化健康主库"), HealthySvc.OpenOrInitialize(MakeEdgeOptions(HealthyResetTemp.DirPath)).bSuccess)) return false;
		if (!TestTrue(TEXT("保存待守护设置"), HealthySvc.SaveSetting(TEXT("ResetGuardKey"), TEXT("KeepMe")).bSuccess)) return false;
		const FString DbPath = HealthySvc.GetPaths().DatabasePath;
		const FString BackupPath = HealthySvc.GetPaths().LatestBackupPath;
		HealthySvc.Close();

		IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
		PlatformFile.SetReadOnly(*BackupPath, true);
		FHeroKillStorageService ResetSvc;
		const FHeroKillStorageResult FailRes = ResetSvc.ResetAndCreateFreshDatabase(MakeEdgeOptions(HealthyResetTemp.DirPath));
		TestFalse(TEXT("旧备份只读时重置必须失败"), FailRes.bSuccess);
		TestEqual(TEXT("旧备份只读时应返回 PathNotWritable"), FailRes.ErrorCode, EHeroKillStorageErrorCode::PathNotWritable);
		TestTrue(TEXT("重置失败后活动主库必须仍在原位"), IFileManager::Get().FileExists(*DbPath));
		TestTrue(TEXT("重置失败后旧备份必须仍在原位"), IFileManager::Get().FileExists(*BackupPath));
		PlatformFile.SetReadOnly(*BackupPath, false);

		FHeroKillStorageService ReopenSvc;
		TestTrue(TEXT("重置失败后普通启动应仍可打开原主库"), ReopenSvc.OpenOrInitialize(MakeEdgeOptions(HealthyResetTemp.DirPath)).bSuccess);
		FString GuardVal;
		TestTrue(TEXT("原设置必须仍可从活动主库回读"), ReopenSvc.LoadSetting(TEXT("ResetGuardKey"), GuardVal).bSuccess);
		TestEqual(TEXT("回读设置内容一致"), GuardVal, FString(TEXT("KeepMe")));
	}

	// 4. S26-R1-02 独立反例 B：同名目录阻断待恢复标记落盘时，绝不得移走坏库，二次普通启动也不得静默建空库。
	{
		FScopedEdgeTempDir MarkerBlockedTemp(TEXT("MarkerBlockedDir"));
		FHeroKillStorageService InitSvc;
		if (!TestTrue(TEXT("初始化库"), InitSvc.OpenOrInitialize(MakeEdgeOptions(MarkerBlockedTemp.DirPath)).bSuccess)) return false;
		const FString DbPath = InitSvc.GetPaths().DatabasePath;
		const FString BackupPath = InitSvc.GetPaths().LatestBackupPath;
		const FString MarkerPath = InitSvc.GetPaths().RecoveryMarkerPath;
		InitSvc.Close();

		FFileHelper::SaveStringToFile(TEXT("CORRUPT_MAIN_MARKER_BLOCKED"), *DbPath);
		FFileHelper::SaveStringToFile(TEXT("CORRUPT_BACKUP_MARKER_BLOCKED"), *BackupPath);
		TestTrue(TEXT("构造同名目录阻断标记文件落盘"), IFileManager::Get().MakeDirectory(*MarkerPath, true));

		FHeroKillStorageService FirstBlocked;
		const FHeroKillStorageResult FirstRes = FirstBlocked.OpenOrInitialize(MakeEdgeOptions(MarkerBlockedTemp.DirPath));
		TestFalse(TEXT("标记落盘失败时首次启动必须阻断"), FirstRes.bSuccess);
		TestTrue(TEXT("标记落盘失败时必须保留原坏库在活动路径"), IFileManager::Get().FileExists(*DbPath));

		FHeroKillStorageService SecondBlocked;
		const FHeroKillStorageResult SecondRes = SecondBlocked.OpenOrInitialize(MakeEdgeOptions(MarkerBlockedTemp.DirPath));
		TestFalse(TEXT("标记持续受阻时二次普通启动绝不得静默建空库"), SecondRes.bSuccess);
		TestTrue(TEXT("二次普通启动后原坏库仍在活动路径"), IFileManager::Get().FileExists(*DbPath));

		// 移除同名目录阻断后，应正常落盘标记、保留坏库并报 DatabaseCorruptNoBackup。
		TestTrue(TEXT("移除阻断标记路径的目录"), IFileManager::Get().DeleteDirectory(*MarkerPath, false, true));
		FHeroKillStorageService UnblockedSvc;
		const FHeroKillStorageResult UnblockedRes = UnblockedSvc.OpenOrInitialize(MakeEdgeOptions(MarkerBlockedTemp.DirPath));
		TestFalse(TEXT("无有效备份仍应报错"), UnblockedRes.bSuccess);
		TestEqual(TEXT("解除阻断后应返回 DatabaseCorruptNoBackup"), UnblockedRes.ErrorCode, EHeroKillStorageErrorCode::DatabaseCorruptNoBackup);
		TestTrue(TEXT("解除阻断后应成功写入待恢复标记"), IFileManager::Get().FileExists(*MarkerPath));
	}

	// 5. S26-R1-02 第 3 轮独立探针反例：重置归档旧库后，新库初始化事务因 player.db-journal 占用失败时，必须把原主库与原备份完整恢复回活动路径，解除占用后普通重启可回读旧设置。
	{
		FScopedEdgeTempDir ResetTxFailTemp(TEXT("ResetNewDbTxFail"));
		FHeroKillStorageService InitSvc;
		if (!TestTrue(TEXT("初始化健康主库"), InitSvc.OpenOrInitialize(MakeEdgeOptions(ResetTxFailTemp.DirPath)).bSuccess)) return false;
		if (!TestTrue(TEXT("保存重置前关键设置"), InitSvc.SaveSetting(TEXT("ResetTxFailKey"), TEXT("OriginalSettingValue")).bSuccess)) return false;
		const FString DbPath = InitSvc.GetPaths().DatabasePath;
		const FString BackupPath = InitSvc.GetPaths().LatestBackupPath;
		const FString JournalPath = DbPath + TEXT("-journal");
		InitSvc.Close();

		// 构造空回滚日志并持有拒绝共享写入的只读句柄：旧库体检放行，但归档后新库建表事务触发 disk I/O error。
		TestTrue(TEXT("创建空回滚日志文件"), FFileHelper::SaveStringToFile(TEXT(""), *JournalPath));
		IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
		{
			IFileHandle* JournalHold = PlatformFile.OpenRead(*JournalPath, /*bAllowWrite=*/false);
			if (TestNotNull(TEXT("持有拒绝共享写入的回滚日志句柄"), JournalHold))
			{
				FHeroKillStorageService ResetSvc;
				const FHeroKillStorageResult ResetFailRes = ResetSvc.ResetAndCreateFreshDatabase(MakeEdgeOptions(ResetTxFailTemp.DirPath));
				TestFalse(TEXT("新库建表事务受阻时重置必须失败"), ResetFailRes.bSuccess);
				TestTrue(TEXT("重置建库失败后原主库必须恢复回活动路径"), IFileManager::Get().FileExists(*DbPath));
				TestTrue(TEXT("重置建库失败后原备份必须恢复回活动路径"), IFileManager::Get().FileExists(*BackupPath));
				delete JournalHold;
			}
		}

		// 解除占用后普通启动，不得报无有效备份，且原设置必须完整回读。
		FHeroKillStorageService RestartSvc;
		const FHeroKillStorageResult RestartRes = RestartSvc.OpenOrInitialize(MakeEdgeOptions(ResetTxFailTemp.DirPath));
		TestTrue(TEXT("解除占用后普通重启必须成功打开原主库"), RestartRes.bSuccess);
		TestFalse(TEXT("恢复原位后普通重启不应触发坏库恢复"), RestartRes.bRecoveredFromBackup);
		FString RecoveredVal;
		TestTrue(TEXT("普通重启后应回读原设置"), RestartSvc.LoadSetting(TEXT("ResetTxFailKey"), RecoveredVal).bSuccess);
		TestEqual(TEXT("回读设置内容应与重置前完全一致"), RecoveredVal, FString(TEXT("OriginalSettingValue")));
	}

	// 6. S26-R1-02 补充：处于待恢复标记（无主库）状态调用重置，若新库事务失败，必须恢复原待恢复标记且清理未提交新库残留。
	{
		FScopedEdgeTempDir MarkerResetFailTemp(TEXT("ResetMarkerTxFail"));
		FHeroKillStorageService InitSvc;
		if (!TestTrue(TEXT("初始化待恢复测试库"), InitSvc.OpenOrInitialize(MakeEdgeOptions(MarkerResetFailTemp.DirPath)).bSuccess)) return false;
		const FString DbPath = InitSvc.GetPaths().DatabasePath;
		const FString BackupPath = InitSvc.GetPaths().LatestBackupPath;
		const FString MarkerPath = InitSvc.GetPaths().RecoveryMarkerPath;
		const FString JournalPath = DbPath + TEXT("-journal");
		InitSvc.Close();

		FFileHelper::SaveStringToFile(TEXT("CORRUPT_MAIN_FOR_MARKER_RESET"), *DbPath);
		FFileHelper::SaveStringToFile(TEXT("CORRUPT_BACKUP_FOR_MARKER_RESET"), *BackupPath);
		FHeroKillStorageService EnterPendingSvc;
		const FHeroKillStorageResult PendingRes = EnterPendingSvc.OpenOrInitialize(MakeEdgeOptions(MarkerResetFailTemp.DirPath));
		TestEqual(TEXT("应进入待恢复无备份状态"), PendingRes.ErrorCode, EHeroKillStorageErrorCode::DatabaseCorruptNoBackup);
		TestTrue(TEXT("待恢复标记应已落盘"), IFileManager::Get().FileExists(*MarkerPath));

		TestTrue(TEXT("创建空回滚日志文件"), FFileHelper::SaveStringToFile(TEXT(""), *JournalPath));
		IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
		{
			IFileHandle* JournalHold = PlatformFile.OpenRead(*JournalPath, /*bAllowWrite=*/false);
			if (TestNotNull(TEXT("持有回滚日志句柄阻断新库事务"), JournalHold))
			{
				FHeroKillStorageService ResetSvc;
				const FHeroKillStorageResult ResetFailRes = ResetSvc.ResetAndCreateFreshDatabase(MakeEdgeOptions(MarkerResetFailTemp.DirPath));
				TestFalse(TEXT("新库建表事务受阻时重置必须失败"), ResetFailRes.bSuccess);
				TestTrue(TEXT("失败后原待恢复标记必须恢复回活动路径"), IFileManager::Get().FileExists(*MarkerPath));
				TestFalse(TEXT("失败后不得遗留未提交的新主库文件"), IFileManager::Get().FileExists(*DbPath));
				delete JournalHold;
			}
		}
		IFileManager::Get().Delete(*JournalPath, false, true);

		FHeroKillStorageService AfterFailRestart;
		const FHeroKillStorageResult AfterFailRes = AfterFailRestart.OpenOrInitialize(MakeEdgeOptions(MarkerResetFailTemp.DirPath));
		TestFalse(TEXT("恢复待恢复标记后普通重启仍不得静默建空库"), AfterFailRes.bSuccess);
		TestEqual(TEXT("普通重启仍应保持 DatabaseCorruptNoBackup"), AfterFailRes.ErrorCode, EHeroKillStorageErrorCode::DatabaseCorruptNoBackup);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS26BackupConsistencyAndMidTxRollbackTest,
	"HeroKill.S26.Storage.BackupConsistencyAndMidTxRollback",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS26BackupConsistencyAndMidTxRollbackTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS26EdgeTestInternal;
	FScopedEdgeTempDir TempDir(TEXT("BackupAndRollback"));

	FHeroKillStorageService Service;
	if (!TestTrue(TEXT("初始化主库"), Service.OpenOrInitialize(MakeEdgeOptions(TempDir.DirPath)).bSuccess)) return false;
	const FString DbPath = Service.GetPaths().DatabasePath;
	const FString BackupPath = Service.GetPaths().LatestBackupPath;

	// 1. S26-R1-03：保存 -> 删除配装 -> 保存设置 后损坏主库，恢复后设置仍在且已删除配装不会复活。
	const FHeroKillStorageResult Save1 = Service.SaveLoadout(MakeEdgeLoadout(10201, TEXT("待删除方案"), TEXT("HERO_DEMO_VANGUARD")));
	TestTrue(TEXT("保存待删除方案"), Save1.bSuccess && Save1.bPrimaryCommitted && Save1.bBackupSucceeded);
	const FHeroKillStorageResult Del1 = Service.DeleteLoadout(10201);
	TestTrue(TEXT("删除配装应同步刷新备份"), Del1.bSuccess && Del1.bPrimaryCommitted && Del1.bBackupSucceeded);
	const FHeroKillStorageResult Set1 = Service.SaveSetting(TEXT("Lang"), TEXT("zh-CN"));
	TestTrue(TEXT("保存设置应同步刷新备份"), Set1.bSuccess && Set1.bPrimaryCommitted && Set1.bBackupSucceeded);

	// 另存一份基准方案用于后续中途回滚与备份失败校验。
	if (!TestTrue(TEXT("保存基准方案 10202"), Service.SaveLoadout(MakeEdgeLoadout(10202, TEXT("旧方案"), TEXT("HERO_DEMO_VANGUARD"))).bSuccess)) return false;

	FFileHelper::SaveStringToFile(TEXT("CORRUPT_AFTER_DELETE_AND_SETTING"), *DbPath);
	FHeroKillStorageService Recovered;
	const FHeroKillStorageResult RecRes = Recovered.OpenOrInitialize(MakeEdgeOptions(TempDir.DirPath));
	TestTrue(TEXT("坏库应从一致备份恢复"), RecRes.bSuccess && RecRes.bRecoveredFromBackup);

	FHeroKillSavedLoadout DeletedCheck;
	FHeroKillLoadoutValidationReport IgnoredVal;
	TestEqual(TEXT("恢复后已删除配装绝不复活"),
		Recovered.LoadLoadout(10201, nullptr, DeletedCheck, IgnoredVal).ErrorCode, EHeroKillStorageErrorCode::NotFound);
	FString LangVal;
	TestTrue(TEXT("恢复后已提交设置完整保留"), Recovered.LoadSetting(TEXT("Lang"), LangVal).bSuccess);
	TestEqual(TEXT("设置内容一致"), LangVal, FString(TEXT("zh-CN")));

	// 2. S26-R1-03：备份发布失败时区分主库已提交与备份失败，且保留上一份有效备份。
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	PlatformFile.SetReadOnly(*BackupPath, true);
	const FHeroKillStorageResult BackupFailSave = Recovered.SaveLoadout(MakeEdgeLoadout(10203, TEXT("主库新提交"), TEXT("HERO_DEMO_STRATEGIST")));
	TestTrue(TEXT("主库事务应提交成功"), BackupFailSave.bSuccess && BackupFailSave.bPrimaryCommitted);
	TestFalse(TEXT("备份发布失败必须标记 bBackupSucceeded=false"), BackupFailSave.bBackupSucceeded);
	TestFalse(TEXT("备份失败应携带明确错误信息"), BackupFailSave.BackupErrorMessage.IsEmpty());
	TestTrue(TEXT("上一份有效备份文件必须依然存在"), IFileManager::Get().FileExists(*BackupPath));
	PlatformFile.SetReadOnly(*BackupPath, false);

	// 验证上一份备份确实仍可打开恢复且含 10202。
	FSQLiteDatabase OldBackupCheck;
	TestTrue(TEXT("旧备份依然完整可读"), OldBackupCheck.Open(*BackupPath, ESQLiteDatabaseOpenMode::ReadOnly) && OldBackupCheck.PerformQuickIntegrityCheck());
	OldBackupCheck.Close();

	// 3. S26-R1-04：事务已更新 HeroLoadouts 并清空 LoadoutSeals 后，第二条槽位冲突必须整体回滚。
	FHeroKillSavedLoadout MidFailEdit = MakeEdgeLoadout(10202, TEXT("中途失败新名称"), TEXT("HERO_DEMO_STRATEGIST"));
	MidFailEdit.Slots.Empty();
	MidFailEdit.Slots.Add({EHeroKillSealCategory::Support, 0, TEXT("SSEAL_DEMO_VALUE_BOOST"), 4});
	MidFailEdit.Slots.Add({EHeroKillSealCategory::Support, 0, TEXT("SSEAL_DEMO_LIMIT_BOOST"), 2}); // 第 2 条槽位撞唯一约束
	const FHeroKillStorageResult MidFailRes = Recovered.SaveLoadout(MidFailEdit);
	TestFalse(TEXT("槽位中途冲突必须失败回滚"), MidFailRes.bSuccess);
	TestFalse(TEXT("中途回滚时 bPrimaryCommitted 为 false"), MidFailRes.bPrimaryCommitted);

	FHeroKillSavedLoadout AfterMidFail;
	TestTrue(TEXT("读取回滚后方案"), Recovered.LoadLoadout(10202, nullptr, AfterMidFail, IgnoredVal).bSuccess);
	TestEqual(TEXT("主记录 Name 已回滚"), AfterMidFail.Name, FString(TEXT("旧方案")));
	TestEqual(TEXT("主记录 HeroId 已回滚"), AfterMidFail.HeroId, FString(TEXT("HERO_DEMO_VANGUARD")));
	TestEqual(TEXT("全部 3 个旧槽位完整保留"), AfterMidFail.Slots.Num(), 3);
	if (AfterMidFail.Slots.Num() == 3)
	{
		TestEqual(TEXT("旧主槽 0 未被清空"), AfterMidFail.Slots[0].SealId, FString(TEXT("MSEAL_DEMO_AEGIS")));
		TestEqual(TEXT("旧辅槽 0 未被改写"), AfterMidFail.Slots[1].SealId, FString(TEXT("SSEAL_DEMO_PROB_BOOST")));
	}

	// 4. S26-R1-03 独立反例 A：纯 V1 十表且版本元数据为 0 的旧库升级前备份必须通过并保留旧本，升级后数据完好。
	{
		FScopedEdgeTempDir PreMigrateTemp(TEXT("PreMigrateV0"));
		const FString OldDbPath = FPaths::Combine(PreMigrateTemp.DirPath, TEXT("player.db"));
		const FString OldBackupsDir = FPaths::Combine(PreMigrateTemp.DirPath, TEXT("Backups"));
		const FString OldLatestBackup = FPaths::Combine(OldBackupsDir, TEXT("player_consistent.db"));
		if (!TestTrue(TEXT("创建纯 V1 十表 v0 旧库"),
			HeroKillPureV1TestFixture::CreatePureV1Database(OldDbPath, 0, TEXT("PreMigrateKey"), TEXT("FromV0"), false))) return false;
		{
			FSQLiteDatabase VerifyV0;
			FString StructErr;
			if (!TestTrue(TEXT("打开纯 V1 v0 源库"), VerifyV0.Open(*OldDbPath, ESQLiteDatabaseOpenMode::ReadOnly))) return false;
			TestTrue(TEXT("源库确为纯 V1 十表 v0（双元数据=0且无 V2 表/列）"),
				HeroKillPureV1TestFixture::VerifyPureV1Structure(VerifyV0, 0, StructErr));
			if (!StructErr.IsEmpty()) AddError(StructErr);
			VerifyV0.Close();
		}

		FHeroKillStorageService UpgradedSvc;
		const FHeroKillStorageResult UpgradeRes = UpgradedSvc.OpenOrInitialize(MakeEdgeOptions(PreMigrateTemp.DirPath));
		TestTrue(TEXT("十表完整的 v0 旧库应完成迁移前备份并成功升级至当前支持版本"), UpgradeRes.bSuccess);

		TArray<FString> PreMigrateFiles;
		IFileManager::Get().FindFiles(PreMigrateFiles, *FPaths::Combine(OldBackupsDir, TEXT("player_premigrate_v0_*.db")), true, false);
		TestTrue(TEXT("Backups 目录应保留校验通过的 v0 迁移前备份"), PreMigrateFiles.Num() >= 1);
		if (PreMigrateFiles.Num() >= 1)
		{
			FSQLiteDatabase PreCheck;
			FString PreStructErr;
			const FString PreFile = FPaths::Combine(OldBackupsDir, PreMigrateFiles[0]);
			TestTrue(TEXT("迁移前备份可读且完整"), PreCheck.Open(*PreFile, ESQLiteDatabaseOpenMode::ReadOnly) && PreCheck.PerformQuickIntegrityCheck());
			TestTrue(TEXT("迁移前备份保持纯 V1 十表 v0 结构"),
				HeroKillPureV1TestFixture::VerifyPureV1Structure(PreCheck, 0, PreStructErr));
			if (!PreStructErr.IsEmpty()) AddError(PreStructErr);
			PreCheck.Close();
		}

		FString UpgradedVal;
		TestTrue(TEXT("升级后旧数据应完整保留"), UpgradedSvc.LoadSetting(TEXT("PreMigrateKey"), UpgradedVal).bSuccess);
		TestEqual(TEXT("升级后设置值一致"), UpgradedVal, FString(TEXT("FromV0")));
		FHeroKillStorageSnapshotInfo UpgradedInfo;
		TestTrue(TEXT("查询升级后快照"), UpgradedSvc.GetSnapshotInfo(UpgradedInfo).bSuccess);
		TestEqual(TEXT("升级后 SchemaVersion 应为当前支持版本"), UpgradedInfo.SchemaVersion, FHeroKillStorageService::SupportedSchemaVersion);
		UpgradedSvc.Close();

		// S26-R1-03 第 3 轮独立探针反例：移除 V1 最新备份并截断活动主库，仅保留 v0 迁移前快照时，必须成功恢复、迁移至 V1 并完整回读原数据。
		TestTrue(TEXT("删除 V1 最新一致备份，仅留 v0 迁移前快照"), IFileManager::Get().Delete(*OldLatestBackup, false, true));
		TestFalse(TEXT("确认 V1 最新备份已移除"), IFileManager::Get().FileExists(*OldLatestBackup));
		TestTrue(TEXT("截断损坏活动主库"), FFileHelper::SaveStringToFile(TEXT("TRUNCATED_CORRUPT_DB"), *OldDbPath));

		FHeroKillStorageService RecoverPreMigrateSvc;
		const FHeroKillStorageResult RecoverPreRes = RecoverPreMigrateSvc.OpenOrInitialize(MakeEdgeOptions(PreMigrateTemp.DirPath));
		TestTrue(TEXT("仅剩 v0 迁移前快照时应成功恢复并迁移至 V1"), RecoverPreRes.bSuccess && RecoverPreRes.bRecoveredFromBackup);
		TestEqual(TEXT("恢复错误码应为 DatabaseCorruptRecovered"), RecoverPreRes.ErrorCode, EHeroKillStorageErrorCode::DatabaseCorruptRecovered);
		TestTrue(TEXT("恢复来源路径应指向 v0 迁移前快照"), RecoverPreRes.BackupUsedPath.Contains(TEXT("player_premigrate_v0_")));
		TestTrue(TEXT("迁移完成后应刷新 V1 一致性备份"), IFileManager::Get().FileExists(*OldLatestBackup));

		FString RecoveredFromPreVal;
		TestTrue(TEXT("从迁移前快照恢复并升级后应完整回读旧设置"), RecoverPreMigrateSvc.LoadSetting(TEXT("PreMigrateKey"), RecoveredFromPreVal).bSuccess);
		TestEqual(TEXT("回读旧设置内容一致"), RecoveredFromPreVal, FString(TEXT("FromV0")));
		FHeroKillStorageSnapshotInfo RecoveredPreInfo;
		TestTrue(TEXT("查询恢复升级后快照"), RecoverPreMigrateSvc.GetSnapshotInfo(RecoveredPreInfo).bSuccess);
		TestEqual(TEXT("恢复并迁移后 SchemaVersion 应为当前支持版本"), RecoveredPreInfo.SchemaVersion, FHeroKillStorageService::SupportedSchemaVersion);
		RecoverPreMigrateSvc.Close();

		// 同时验证高版本保护不受影响：若仅剩高版本备份且主库损坏，绝不得降级恢复。
		{
			const int32 HigherVer = FHeroKillStorageService::SupportedSchemaVersion + 1;
			FScopedEdgeTempDir HighVerBackupTemp(TEXT("HighVerBackupReject"));
			FHeroKillStorageService HighInit;
			if (!TestTrue(TEXT("初始化高版本备份测试库"), HighInit.OpenOrInitialize(MakeEdgeOptions(HighVerBackupTemp.DirPath)).bSuccess)) return false;
			const FString HighDbPath = HighInit.GetPaths().DatabasePath;
			const FString HighBackupPath = HighInit.GetPaths().LatestBackupPath;
			HighInit.Close();

			{
				FSQLiteDatabase BumpBackup;
				if (!TestTrue(TEXT("将唯一备份升至高版本"), BumpBackup.Open(*HighBackupPath, ESQLiteDatabaseOpenMode::ReadWrite))) return false;
				TestTrue(TEXT("备份插入高版本记录"), BumpBackup.Execute(
					*FString::Printf(TEXT("INSERT INTO SchemaVersions (Version, AppliedAt, Description) VALUES (%d, '2026-12-20T00:00:00Z', 'Higher');"), HigherVer)));
				TestTrue(TEXT("备份设置高版本 user_version"), BumpBackup.SetUserVersion(HigherVer));
				BumpBackup.Close();
			}
			TestTrue(TEXT("损坏活动主库"), FFileHelper::SaveStringToFile(TEXT("CORRUPT_WITH_HIGH_VER_BACKUP"), *HighDbPath));

			FHeroKillStorageService RejectHighBackupSvc;
			const FHeroKillStorageResult RejectHighRes = RejectHighBackupSvc.OpenOrInitialize(MakeEdgeOptions(HighVerBackupTemp.DirPath));
			TestFalse(TEXT("仅剩高版本备份时严禁降级恢复"), RejectHighRes.bSuccess);
			TestEqual(TEXT("仅剩高版本备份应明确返回 IncompatibleHigherVersion"), RejectHighRes.ErrorCode, EHeroKillStorageErrorCode::IncompatibleHigherVersion);
			TestEqual(TEXT("应报告发现的高版本备份版本号"), RejectHighRes.FoundSchemaVersion, HigherVer);
		}

		// S26-R1-03 第 4 轮独立探针反例：同一隔离目录中高版本最新备份与纯 V1 v0 旧迁移前快照（Theme=Old）并存时，
		// 主库截断后首次与再次普通启动都必须阻止回退至旧快照，且完整保留高版本最新备份的原始字节、版本号与新设置。
		{
			FScopedEdgeTempDir MixedBackupTemp(TEXT("MixedHighAndPreMigrate"));
			const FString MixedDbPath = FPaths::Combine(MixedBackupTemp.DirPath, TEXT("player.db"));
			const FString MixedBackupsDir = FPaths::Combine(MixedBackupTemp.DirPath, TEXT("Backups"));
			const FString MixedLatestBackup = FPaths::Combine(MixedBackupsDir, TEXT("player_consistent.db"));
			if (!TestTrue(TEXT("创建纯 V1 v0 混合场景源库"),
				HeroKillPureV1TestFixture::CreatePureV1Database(MixedDbPath, 0, TEXT("Theme"), TEXT("Old"), false))) return false;
			{
				FSQLiteDatabase VerifyV0;
				FString StructErr;
				if (!TestTrue(TEXT("打开混合纯 V1 v0 源库"), VerifyV0.Open(*MixedDbPath, ESQLiteDatabaseOpenMode::ReadOnly))) return false;
				TestTrue(TEXT("混合源库确为纯 V1 十表 v0"),
					HeroKillPureV1TestFixture::VerifyPureV1Structure(VerifyV0, 0, StructErr));
				if (!StructErr.IsEmpty()) AddError(StructErr);
				VerifyV0.Close();
			}

			FHeroKillStorageService UpgradedMixed;
			if (!TestTrue(TEXT("v0 升级生成迁移前快照"), UpgradedMixed.OpenOrInitialize(MakeEdgeOptions(MixedBackupTemp.DirPath)).bSuccess)) return false;
			TArray<FString> MixedPreFiles;
			IFileManager::Get().FindFiles(MixedPreFiles, *FPaths::Combine(MixedBackupsDir, TEXT("player_premigrate_v0_*.db")), true, false);
			TestTrue(TEXT("确认已生成 v0 迁移前快照"), MixedPreFiles.Num() >= 1);

			const FHeroKillStorageResult SaveNewRes = UpgradedMixed.SaveSetting(TEXT("Theme"), TEXT("New"));
			TestTrue(TEXT("写入新设置 Theme=New 并刷新最新备份"), SaveNewRes.bSuccess && SaveNewRes.bPrimaryCommitted && SaveNewRes.bBackupSucceeded);
			UpgradedMixed.Close();

			// 将最新备份两处版本元数据升至 SupportedSchemaVersion + 1，模拟已由高版本客户端刷新过的最新备份，并记录原始字节。
			const int32 HigherVer = FHeroKillStorageService::SupportedSchemaVersion + 1;
			{
				FSQLiteDatabase BumpLatest;
				if (!TestTrue(TEXT("打开最新备份升至高版本"), BumpLatest.Open(*MixedLatestBackup, ESQLiteDatabaseOpenMode::ReadWrite))) return false;
				TestTrue(TEXT("最新备份插入高版本记录"), BumpLatest.Execute(
					*FString::Printf(TEXT("INSERT INTO SchemaVersions (Version, AppliedAt, Description) VALUES (%d, '2026-12-20T09:00:00Z', 'Higher');"), HigherVer)));
				TestTrue(TEXT("最新备份设置高版本 user_version"), BumpLatest.SetUserVersion(HigherVer));
				TestTrue(TEXT("最新备份完整性校验通过"), BumpLatest.PerformQuickIntegrityCheck());
				BumpLatest.Close();
			}
			TArray<uint8> HighBackupBytesBefore;
			TestTrue(TEXT("读取高版本最新备份原始字节"), FFileHelper::LoadFileToArray(HighBackupBytesBefore, *MixedLatestBackup));

			// 截断主库后首次普通启动：必须识别高版本最新备份并阻断，绝不得回退至 v0 快照或覆盖最新备份。
			TestTrue(TEXT("截断混合场景活动主库"), FFileHelper::SaveStringToFile(TEXT("TRUNCATED_MIXED_DB"), *MixedDbPath));
			FHeroKillStorageService FirstMixedRestart;
			const FHeroKillStorageResult FirstMixedRes = FirstMixedRestart.OpenOrInitialize(MakeEdgeOptions(MixedBackupTemp.DirPath));
			TestFalse(TEXT("高版本最新备份与旧快照并存时首次启动必须阻断"), FirstMixedRes.bSuccess);
			TestFalse(TEXT("不得伪报从旧快照恢复成功"), FirstMixedRes.bRecoveredFromBackup);
			TestEqual(TEXT("首次启动应返回 IncompatibleHigherVersion"), FirstMixedRes.ErrorCode, EHeroKillStorageErrorCode::IncompatibleHigherVersion);
			TestEqual(TEXT("首次启动应报告高版本号"), FirstMixedRes.FoundSchemaVersion, HigherVer);
			TestFalse(TEXT("主库路径不得被旧快照写回"), IFileManager::Get().FileExists(*MixedDbPath));

			// 再次普通启动：同样必须继续阻断，保留高版本备份原貌。
			FHeroKillStorageService SecondMixedRestart;
			const FHeroKillStorageResult SecondMixedRes = SecondMixedRestart.OpenOrInitialize(MakeEdgeOptions(MixedBackupTemp.DirPath));
			TestFalse(TEXT("再次普通启动仍必须阻断"), SecondMixedRes.bSuccess);
			TestEqual(TEXT("再次普通启动仍应返回 IncompatibleHigherVersion"), SecondMixedRes.ErrorCode, EHeroKillStorageErrorCode::IncompatibleHigherVersion);
			TestFalse(TEXT("再次普通启动不得静默新建或回退主库"), IFileManager::Get().FileExists(*MixedDbPath));

			// 核验高版本最新备份的原始字节、版本号与新设置 Theme=New 完好无损。
			TArray<uint8> HighBackupBytesAfter;
			TestTrue(TEXT("读取两次启动后高版本最新备份字节"), FFileHelper::LoadFileToArray(HighBackupBytesAfter, *MixedLatestBackup));
			TestEqual(TEXT("高版本最新备份原始字节必须完全未被覆盖"), HighBackupBytesAfter, HighBackupBytesBefore);

			FSQLiteDatabase VerifyHighBackup;
			TestTrue(TEXT("只读打开高版本最新备份复核"), VerifyHighBackup.Open(*MixedLatestBackup, ESQLiteDatabaseOpenMode::ReadOnly));
			int32 BackupUserVer = -1;
			VerifyHighBackup.GetUserVersion(BackupUserVer);
			TestEqual(TEXT("高版本最新备份 user_version 仍应为高版本"), BackupUserVer, HigherVer);
			FString BackupThemeVal;
			VerifyHighBackup.Execute(TEXT("SELECT SettingValue FROM GameSettings WHERE SettingKey = 'Theme';"), [&BackupThemeVal](const FSQLitePreparedStatement& Stmt)
			{
				Stmt.GetColumnValueByIndex(0, BackupThemeVal);
				return ESQLitePreparedStatementExecuteRowResult::Stop;
			});
			VerifyHighBackup.Close();
			TestEqual(TEXT("高版本最新备份仍保留新设置 Theme=New"), BackupThemeVal, FString(TEXT("New")));
		}
	}

	// 5. S26-R1-03 独立反例 B：ReplaceFileW 实测失败（写拒绝 ACL 绕过 IsReadOnly 前置）与 1177 部分替换遗留 .prev 恢复。
	{
		FScopedEdgeTempDir PrevRecoverTemp(TEXT("ReplacePrevRecover"));
		FHeroKillStorageService PrevSvc;
		if (!TestTrue(TEXT("初始化替换恢复库"), PrevSvc.OpenOrInitialize(MakeEdgeOptions(PrevRecoverTemp.DirPath)).bSuccess)) return false;
		if (!TestTrue(TEXT("保存关键设置"), PrevSvc.SaveSetting(TEXT("PrevKey"), TEXT("SavedBefore1177")).bSuccess)) return false;
		const FString PrevDbPath = PrevSvc.GetPaths().DatabasePath;
		const FString PrevBackupPath = PrevSvc.GetPaths().LatestBackupPath;
		const FString PrevHoldPath = PrevBackupPath + TEXT(".prev");

		// 持有目标备份只读句柄（不设只读属性，绕过 IsReadOnly 前置）以实测 ReplaceFileW 系统调用失败分支。
		{
			IFileHandle* HoldBackupHandle = PlatformFile.OpenRead(*PrevBackupPath, /*bAllowWrite=*/false);
			if (TestNotNull(TEXT("持有目标备份句柄以阻断 ReplaceFileW"), HoldBackupHandle))
			{
				const FHeroKillStorageResult ReplaceFail = PrevSvc.SaveSetting(TEXT("AfterReplaceFail"), TEXT("PrimaryOnly"));
				TestTrue(TEXT("ReplaceFileW 失败时主库仍提交成功"), ReplaceFail.bSuccess && ReplaceFail.bPrimaryCommitted);
				TestFalse(TEXT("ReplaceFileW 失败时备份必须标记失败"), ReplaceFail.bBackupSucceeded);
				TestTrue(TEXT("ReplaceFileW 失败后上一份备份文件仍存在"), IFileManager::Get().FileExists(*PrevBackupPath));
				delete HoldBackupHandle;
			}
		}
		PrevSvc.Close();

		// 模拟 Windows ReplaceFileW 返回 1177 后目标备份缺失、上一份有效副本仅位于 .prev 的场景。
		TestTrue(TEXT("将有效备份移至 .prev 模拟替换中断遗留"), IFileManager::Get().Move(*PrevHoldPath, *PrevBackupPath, true, true));
		TestFalse(TEXT("确认主备份路径缺失"), IFileManager::Get().FileExists(*PrevBackupPath));
		FFileHelper::SaveStringToFile(TEXT("CORRUPT_PRIMARY_RECOVER_FROM_PREV"), *PrevDbPath);

		FHeroKillStorageService RecoverFromPrev;
		const FHeroKillStorageResult PrevRecRes = RecoverFromPrev.OpenOrInitialize(MakeEdgeOptions(PrevRecoverTemp.DirPath));
		TestTrue(TEXT("应从 .prev 候选副本成功恢复主库"), PrevRecRes.bSuccess && PrevRecRes.bRecoveredFromBackup);
		TestTrue(TEXT("恢复来源路径应记录 .prev 备份"), PrevRecRes.BackupUsedPath.EndsWith(TEXT(".prev")));
		FString RecoveredPrevVal;
		TestTrue(TEXT("从 .prev 恢复后可回读历史设置"), RecoverFromPrev.LoadSetting(TEXT("PrevKey"), RecoveredPrevVal).bSuccess);
		TestEqual(TEXT("恢复设置内容一致"), RecoveredPrevVal, FString(TEXT("SavedBefore1177")));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS26ClassificationAndLockIsolationTest,
	"HeroKill.S26.Storage.LockAclAndCorruptClassification",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS26ClassificationAndLockIsolationTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS26EdgeTestInternal;
	FScopedEdgeTempDir TempDir(TEXT("ClassifyLockAcl"));

	FHeroKillStorageService Service;
	if (!TestTrue(TEXT("初始化主库"), Service.OpenOrInitialize(MakeEdgeOptions(TempDir.DirPath, 2, 10)).bSuccess)) return false;
	const FString DbPath = Service.GetPaths().DatabasePath;
	if (!TestTrue(TEXT("保存测试方案"), Service.SaveLoadout(MakeEdgeLoadout(10301, TEXT("权限分类方案"), TEXT("HERO_DEMO_VANGUARD"))).bSuccess)) return false;
	Service.Close();

	// 1. 只读属性文件：只读查询成功且写操作返回 PathNotWritable（绝不触发坏库搬移）。
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	PlatformFile.SetReadOnly(*DbPath, true);
	{
		FHeroKillStorageService ReadOnlySvc;
		TestTrue(TEXT("只读属性文件允许启动查询"), ReadOnlySvc.OpenOrInitialize(MakeEdgeOptions(TempDir.DirPath, 2, 10)).bSuccess);
		FHeroKillSavedLoadout Loaded;
		FHeroKillLoadoutValidationReport Ignored;
		TestTrue(TEXT("只读属性文件允许 LoadLoadout"), ReadOnlySvc.LoadLoadout(10301, nullptr, Loaded, Ignored).bSuccess);
		const FHeroKillStorageResult WriteRo = ReadOnlySvc.SaveLoadout(MakeEdgeLoadout(10301, TEXT("只读拦截"), TEXT("HERO_DEMO_VANGUARD")));
		TestEqual(TEXT("只读属性写操作返回 PathNotWritable"), WriteRo.ErrorCode, EHeroKillStorageErrorCode::PathNotWritable);
	}
	PlatformFile.SetReadOnly(*DbPath, false);

#if PLATFORM_WINDOWS
	// 2. Windows ACL 写拒绝（无只读属性）：只读查询与启动回读必须真实成功，写操作返回 PathNotWritable 且不搬移主库。
	{
		FHeroKillStorageService ActiveSvc;
		if (!TestTrue(TEXT("重新打开正常服务"), ActiveSvc.OpenOrInitialize(MakeEdgeOptions(TempDir.DirPath, 2, 10)).bSuccess)) return false;

		FScopedDenyWriteAcl DenyWrite(DbPath);
		if (TestTrue(TEXT("施加 Windows 写拒绝 ACL"), DenyWrite.bApplied))
		{
			TestFalse(TEXT("确认文件未设只读属性以验证纯 ACL 写拒绝"), PlatformFile.IsReadOnly(*DbPath));

			const FHeroKillStorageResult AclSave = ActiveSvc.SaveLoadout(MakeEdgeLoadout(10301, TEXT("ACL拦截"), TEXT("HERO_DEMO_VANGUARD")));
			TestFalse(TEXT("写拒绝 ACL 下保存必须失败"), AclSave.bSuccess);
			TestEqual(TEXT("ACL 写操作必须返回 PathNotWritable 而非 LockConflict"), AclSave.ErrorCode, EHeroKillStorageErrorCode::PathNotWritable);
			TestEqual(TEXT("ACL 拒绝不应走锁重试"), AclSave.RetryAttemptsUsed, 0);

			FHeroKillSavedLoadout AclLoaded;
			FHeroKillLoadoutValidationReport AclVal;
			const FHeroKillStorageResult AclLoad = ActiveSvc.LoadLoadout(10301, nullptr, AclLoaded, AclVal);
			TestTrue(TEXT("写拒绝 ACL 下只读 LoadLoadout 必须真实成功"), AclLoad.bSuccess);
			TestEqual(TEXT("ACL 只读回读方案名称一致"), AclLoaded.Name, FString(TEXT("权限分类方案")));
			TestEqual(TEXT("ACL 只读回读全部 3 个槽位"), AclLoaded.Slots.Num(), 3);

			FHeroKillStorageService AclSvc;
			const FHeroKillStorageResult AclInit = AclSvc.OpenOrInitialize(MakeEdgeOptions(TempDir.DirPath, 2, 10));
			TestTrue(TEXT("写拒绝 ACL 下已有健康库应以只读模式启动成功"), AclInit.bSuccess);
			FHeroKillSavedLoadout AclInitLoaded;
			TestTrue(TEXT("ACL 只读启动后应能回读已存配装"), AclSvc.LoadLoadout(10301, nullptr, AclInitLoaded, AclVal).bSuccess);
			TestEqual(TEXT("ACL 只读启动回读名称一致"), AclInitLoaded.Name, FString(TEXT("权限分类方案")));
			const FHeroKillStorageResult AclWriteAfterInit = AclSvc.SaveSetting(TEXT("AclWriteTest"), TEXT("Blocked"));
			TestEqual(TEXT("ACL 只读启动后写操作仍必须返回 PathNotWritable"), AclWriteAfterInit.ErrorCode, EHeroKillStorageErrorCode::PathNotWritable);
			TestTrue(TEXT("ACL 写拒绝绝不得搬移主库"), IFileManager::Get().FileExists(*DbPath));
		}
	}
#endif

	// 3. S26-R1-04：启动体检期间（quick_check/元数据查询）发生真实读 I/O 故障时，必须归类为 IoFailure 且主库原位不动。
	{
		TArray<uint8> DbBytesBefore;
		TestTrue(TEXT("读取 I/O 故障注入前主库字节快照"), FFileHelper::LoadFileToArray(DbBytesBefore, *DbPath));
		{
			// 放行打开与语句准备阶段的首页读取，令 PRAGMA quick_check 扫描页时触发真实 SQLITE_IOERR_READ（且不触发引擎准备日志警告）。
			FHeroKillScopedStorageReadIoFault ReadIoFault(4);
			FHeroKillStorageService IoFailSvc;
			const FHeroKillStorageResult IoFailRes = IoFailSvc.OpenOrInitialize(MakeEdgeOptions(TempDir.DirPath, 2, 10));
			TestFalse(TEXT("读 I/O 故障时启动必须失败"), IoFailRes.bSuccess);
			TestEqual(TEXT("读 I/O 故障必须归类为 IoFailure 而非损坏恢复"), IoFailRes.ErrorCode, EHeroKillStorageErrorCode::IoFailure);
			TestFalse(TEXT("读 I/O 故障不得触发备份恢复"), IoFailRes.bRecoveredFromBackup);
			TestTrue(TEXT("读 I/O 故障不得产出坏库搬移路径"), IoFailRes.PreservedCorruptPath.IsEmpty());
			TestTrue(TEXT("读 I/O 故障后主库必须仍在原位"), IFileManager::Get().FileExists(*DbPath));
		}
		TArray<uint8> DbBytesAfter;
		TestTrue(TEXT("读取 I/O 故障解除后主库字节快照"), FFileHelper::LoadFileToArray(DbBytesAfter, *DbPath));
		TestEqual(TEXT("读 I/O 故障期间主库字节完全未被改动"), DbBytesAfter, DbBytesBefore);
	}

	// 4. 另一连接持锁期间启动：必须报 LockConflict 且禁止把被锁主库误当坏库搬走。
	{
		FSQLiteDatabase Locker;
		if (!TestTrue(TEXT("第二连接持锁打开"), Locker.Open(*DbPath, ESQLiteDatabaseOpenMode::ReadWrite))) return false;
		TestTrue(TEXT("第二连接开启独占事务"), Locker.Execute(TEXT("BEGIN EXCLUSIVE;")));

		FHeroKillStorageService LockedStartup;
		const FHeroKillStorageResult LockedInit = LockedStartup.OpenOrInitialize(MakeEdgeOptions(TempDir.DirPath, 2, 10));
		TestFalse(TEXT("持锁期间启动应失败"), LockedInit.bSuccess);
		TestEqual(TEXT("持锁期间启动应返回 LockConflict"), LockedInit.ErrorCode, EHeroKillStorageErrorCode::LockConflict);
		TestTrue(TEXT("持锁期间禁止将主库当作坏库搬走"), IFileManager::Get().FileExists(*DbPath));
		TestTrue(TEXT("持锁期间不应产出伪恢复标记"), LockedInit.PreservedCorruptPath.IsEmpty());

		Locker.Execute(TEXT("ROLLBACK;"));
		Locker.Close();
	}

	// 释放锁后正常启动，确认无需备份恢复且方案完好。
	{
		FHeroKillStorageService CleanSvc;
		const FHeroKillStorageResult CleanRes = CleanSvc.OpenOrInitialize(MakeEdgeOptions(TempDir.DirPath, 2, 10));
		TestTrue(TEXT("解锁后正常启动成功"), CleanRes.bSuccess);
		TestFalse(TEXT("解锁后不应触发坏库恢复"), CleanRes.bRecoveredFromBackup);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS26LatestBackupUnavailableTest,
	"HeroKill.S26.Storage.LatestBackupUnavailable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS26LatestBackupUnavailableTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS26EdgeTestInternal;
	FScopedEdgeTempDir TempDir(TEXT("LatestBackupUnavailable"));
	const FHeroKillStorageOptions Options = MakeEdgeOptions(TempDir.DirPath);
	FHeroKillStorageService Service;
	const FString SeedDbPath = FPaths::Combine(TempDir.DirPath, TEXT("player.db"));
	if (!TestTrue(TEXT("创建纯 V1 v0 源库"),
		HeroKillPureV1TestFixture::CreatePureV1Database(SeedDbPath, 0, TEXT("Theme"), TEXT("Old"), false))) return false;
	{
		FSQLiteDatabase VerifyV0;
		FString StructErr;
		if (!TestTrue(TEXT("打开源库复核纯 V1 v0"), VerifyV0.Open(*SeedDbPath, ESQLiteDatabaseOpenMode::ReadOnly))) return false;
		TestTrue(TEXT("源库确为纯 V1 十表 v0"), HeroKillPureV1TestFixture::VerifyPureV1Structure(VerifyV0, 0, StructErr));
		if (!StructErr.IsEmpty()) AddError(StructErr);
		VerifyV0.Close();
	}
	if (!TestTrue(TEXT("升级并生成迁移前快照"), Service.OpenOrInitialize(Options).bSuccess)) return false;
	const FHeroKillStoragePaths Paths = Service.GetPaths();
	TArray<FString> OldSnapshots;
	IFileManager::Get().FindFiles(OldSnapshots, *FPaths::Combine(Paths.BackupsDir, TEXT("player_premigrate_v0_*.db")), true, false);
	if (!TestTrue(TEXT("存在旧迁移前快照"), !OldSnapshots.IsEmpty())) return false;
	const FHeroKillStorageResult SaveNew = Service.SaveSetting(TEXT("Theme"), TEXT("New"));
	if (!TestTrue(TEXT("新设置已提交并刷新最新备份"), SaveNew.bPrimaryCommitted && SaveNew.bBackupSucceeded)) return false;
	Service.Close();
	TArray<uint8> LatestBytes;
	if (!TestTrue(TEXT("记录最新备份原始字节"), FFileHelper::LoadFileToArray(LatestBytes, *Paths.LatestBackupPath))) return false;

	// 使用真实第二连接持有最新备份写事务；两次普通启动都必须保留待恢复标记。
	FSQLiteDatabase Locker;
	if (!TestTrue(TEXT("第二连接打开最新备份"), Locker.Open(*Paths.LatestBackupPath, ESQLiteDatabaseOpenMode::ReadWrite))) return false;
	TestTrue(TEXT("占用最新备份"), Locker.Execute(TEXT("BEGIN IMMEDIATE;")));
	TestTrue(TEXT("截断主库"), FFileHelper::SaveStringToFile(TEXT("TRUNCATED_PRIMARY"), *Paths.DatabasePath));
	for (int32 Attempt = 0; Attempt < 2; ++Attempt)
	{
		const FHeroKillStorageResult Result = Service.OpenOrInitialize(Options);
		TestFalse(TEXT("占用期间启动必须失败"), Result.bSuccess);
		TestFalse(TEXT("占用期间禁止回退旧快照"), Result.bRecoveredFromBackup);
		TestEqual(TEXT("明确返回锁冲突"), Result.ErrorCode, EHeroKillStorageErrorCode::LockConflict);
		TestEqual(TEXT("诊断定位最新备份"), Result.TargetPath, Paths.LatestBackupPath);
		TestTrue(TEXT("保留待恢复标记"), IFileManager::Get().FileExists(*Paths.RecoveryMarkerPath));
		TestFalse(TEXT("禁止将旧设置写回活动库"), IFileManager::Get().FileExists(*Paths.DatabasePath));
		Service.Close();
	}
	TestTrue(TEXT("释放备份事务"), Locker.Execute(TEXT("ROLLBACK;")));
	Locker.Close();
	TArray<uint8> AfterLockBytes;
	TestTrue(TEXT("解锁后读取最新备份"), FFileHelper::LoadFileToArray(AfterLockBytes, *Paths.LatestBackupPath));
	TestEqual(TEXT("锁冲突期间最新备份字节未改变"), AfterLockBytes, LatestBytes);

	{
		// 最新备份已解除占用，注入体检读取故障，验证 I/O 异常也不会回退旧快照。
		FHeroKillScopedStorageReadIoFault Fault(4);
		const FHeroKillStorageResult IoResult = Service.OpenOrInitialize(Options);
		TestFalse(TEXT("最新备份 I/O 故障时必须停止恢复"), IoResult.bSuccess || IoResult.bRecoveredFromBackup);
		TestEqual(TEXT("最新备份读取故障返回 IoFailure"), IoResult.ErrorCode, EHeroKillStorageErrorCode::IoFailure);
		TestEqual(TEXT("I/O 故障诊断定位最新备份"), IoResult.TargetPath, Paths.LatestBackupPath);
		TestTrue(TEXT("I/O 故障期间保留待恢复标记"), IFileManager::Get().FileExists(*Paths.RecoveryMarkerPath));
		TestFalse(TEXT("I/O 故障期间禁止回退旧快照"), IFileManager::Get().FileExists(*Paths.DatabasePath));
	}
	const FHeroKillStorageResult Recovered = Service.OpenOrInitialize(Options);
	TestTrue(TEXT("解除占用后普通启动恢复成功"), Recovered.bSuccess && Recovered.bRecoveredFromBackup);
	TestEqual(TEXT("实际恢复来源是最新备份"), Recovered.BackupUsedPath, Paths.LatestBackupPath);
	FString Theme;
	TestTrue(TEXT("正常回读恢复设置"), Service.LoadSetting(TEXT("Theme"), Theme).bSuccess);
	TestEqual(TEXT("恢复的是新设置"), Theme, FString(TEXT("New")));
	TestFalse(TEXT("恢复成功后清理标记"), IFileManager::Get().FileExists(*Paths.RecoveryMarkerPath));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS26BackupTargetReadFailureTest,
	"HeroKill.S26.Storage.BackupTargetReadFailure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS26BackupTargetReadFailureTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS26EdgeTestInternal;
	FScopedEdgeTempDir TempDir(TEXT("BackupTargetReadFailure"));
	FHeroKillStorageService Service;
	if (!TestTrue(TEXT("创建 V1 测试库"), Service.OpenOrInitialize(MakeEdgeOptions(TempDir.DirPath)).bSuccess)) return false;
	if (!TestTrue(TEXT("写入主库初始设置"), Service.SaveSetting(TEXT("Theme"), TEXT("Old")).bBackupSucceeded)) return false;
	const FString TargetPath = Service.GetPaths().LatestBackupPath;
	const int32 HigherVer = FHeroKillStorageService::SupportedSchemaVersion + 1;
	FSQLiteDatabase HigherBackup;
	if (!TestTrue(TEXT("打开目标备份"), HigherBackup.Open(*TargetPath, ESQLiteDatabaseOpenMode::ReadWrite))) return false;
	TestTrue(TEXT("模拟高版本元数据"), HigherBackup.Execute(
		*FString::Printf(TEXT("INSERT INTO SchemaVersions (Version, AppliedAt, Description) VALUES (%d, '2026-12-20T00:00:00Z', 'Higher');"), HigherVer)));
	TestTrue(TEXT("设置高版本号"), HigherBackup.SetUserVersion(HigherVer));
	TestTrue(TEXT("高版本备份写入新设置"), HigherBackup.Execute(TEXT("UPDATE GameSettings SET SettingValue='New' WHERE SettingKey='Theme';")));
	TestTrue(TEXT("高版本备份完整性检查通过"), HigherBackup.PerformQuickIntegrityCheck());
	HigherBackup.Close();
	TArray<uint8> OriginalBytes;
	if (!TestTrue(TEXT("记录高版本备份原始字节"), FFileHelper::LoadFileToArray(OriginalBytes, *TargetPath))) return false;
	const FHeroKillStorageResult WithoutFault = Service.CreateVerifiedBackup();
	TestFalse(TEXT("无故障时拒绝高版本目标"), WithoutFault.bSuccess || WithoutFault.bBackupSucceeded);
	TestTrue(TEXT("无故障时明确诊断高版本"), WithoutFault.BackupErrorMessage.Contains(TEXT("高版本")));

	// 仅登记本夹具注入 I/O 故障时 SQLiteCore 产生的预期打开与准备语句日志；其他告警仍计入测试结果。
	AddExpectedError(TEXT("Failed to open database '.*/TempS26EdgeTests/BackupTargetReadFailure_[0-9A-F]+/Backups/(tmp_backup_[0-9_]+|player_consistent)[.]db': disk I/O error"),
		EAutomationExpectedErrorFlags::Contains, 0);
	AddExpectedError(TEXT("Failed to create prepared statement from 'PRAGMA quick_check;': disk I/O error"),
		EAutomationExpectedErrorFlags::Contains, 0, false);
	// 逐步增加只读 VFS 放行次数，分别验证显式备份及提交后自动备份；以诊断定位目标检查，不依赖固定读取次数。
	for (const bool bAutoBackup : {false, true})
	{
		bool bReachedTarget = false;
		for (int32 ReadCount = 0; ReadCount < 256; ++ReadCount)
		{
			FHeroKillStorageResult Result;
			{
				FHeroKillScopedStorageReadIoFault Fault(ReadCount);
				Result = bAutoBackup ? Service.SaveSetting(TEXT("Theme"), TEXT("MainOnly")) : Service.CreateVerifiedBackup();
			}
			TestFalse(TEXT("任何故障位置都不得报告备份成功"), Result.bBackupSucceeded);
			TestEqual(TEXT("主库提交与备份结果分离"), Result.bPrimaryCommitted, bAutoBackup);
			TestEqual(TEXT("自动备份失败不否定主库提交，显式备份失败返回失败"), Result.bSuccess, bAutoBackup);
			TArray<uint8> ActualBytes;
			if (!TestTrue(TEXT("读取目标原始字节"), FFileHelper::LoadFileToArray(ActualBytes, *TargetPath))) return false;
			if (!TestEqual(TEXT("高版本目标字节完整保留"), ActualBytes, OriginalBytes)) return false;
			if (Result.BackupErrorMessage.Contains(TEXT("备份目标体检失败"))
				&& Result.BackupErrorMessage.Contains(TargetPath)
				&& Result.BackupErrorMessage.Contains(TEXT("I/O"), ESearchCase::IgnoreCase))
			{
				bReachedTarget = true;
				break;
			}
		}
		if (!TestTrue(TEXT("故障确实命中目标备份体检阶段"), bReachedTarget)) return false;
	}
	FString PrimaryValue;
	TestTrue(TEXT("主库事务已实际落盘"), Service.LoadSetting(TEXT("Theme"), PrimaryValue).bSuccess);
	TestEqual(TEXT("主库保留新提交的设置"), PrimaryValue, FString(TEXT("MainOnly")));
	if (!TestTrue(TEXT("故障解除后只读打开高版本备份"), HigherBackup.Open(*TargetPath, ESQLiteDatabaseOpenMode::ReadOnly))) return false;
	int32 Version = 0;
	TestTrue(TEXT("读取高版本号"), HigherBackup.GetUserVersion(Version));
	TestEqual(TEXT("目标仍为高版本"), Version, HigherVer);
	FString TargetValue;
	HigherBackup.Execute(TEXT("SELECT SettingValue FROM GameSettings WHERE SettingKey='Theme';"), [&TargetValue](const FSQLitePreparedStatement& Stmt)
	{
		Stmt.GetColumnValueByIndex(0, TargetValue);
		return ESQLitePreparedStatementExecuteRowResult::Stop;
	});
	HigherBackup.Close();
	TestEqual(TEXT("备份仍保留原始新设置"), TargetValue, FString(TEXT("New")));
	return true;
}
