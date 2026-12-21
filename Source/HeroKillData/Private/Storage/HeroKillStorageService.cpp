// 版权与工程归属：HeroKill
// 职责：实现 FHeroKillStorageService 核心生命周期、共用连接/写事务入口、设置读写与显式重置接口。
// 依赖：HeroKillStorageService.h 与 HeroKillStorageInternal.h。
// 生命周期边界：每次读写按 FScopedSqliteDb 打开并在离开作用域时自动关闭，绝不在无备份坏库后静默建空库。

#include "Storage/HeroKillStorageService.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Storage/HeroKillStorageInternal.h"

struct FHeroKillStorageService::FImpl
{
	FHeroKillStorageOptions Options;
	FHeroKillStoragePaths Paths;
	bool bInitialized = false;
	int32 ActiveSchemaVersion = 0;
};

namespace HeroKillStorageInternal
{
	EHeroKillStorageErrorCode ProbeStatusToStorageError(EHeroKillOpenProbeStatus Probe)
	{
		switch (Probe)
		{
		case EHeroKillOpenProbeStatus::Locked:
			return EHeroKillStorageErrorCode::LockConflict;
		case EHeroKillOpenProbeStatus::AccessDenied:
			return EHeroKillStorageErrorCode::PathNotWritable;
		case EHeroKillOpenProbeStatus::IoFailure:
			return EHeroKillStorageErrorCode::IoFailure;
		default:
			return EHeroKillStorageErrorCode::None;
		}
	}

	FHeroKillStorageResult MakeWriteFailureResult(
		const FString& TargetPath,
		bool bBusy,
		bool bAccessDenied,
		int32 FoundHigherVersion,
		int32 AttemptsUsed,
		const FString& ErrorMsg)
	{
		FHeroKillStorageResult Result;
		Result.bSuccess = false;
		Result.bPrimaryCommitted = false;
		Result.TargetPath = TargetPath;
		Result.RetryAttemptsUsed = AttemptsUsed;
		Result.SupportedSchemaVersion = CurrentSchemaVersion;

		if (FoundHigherVersion > CurrentSchemaVersion)
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::IncompatibleHigherVersion;
			Result.FoundSchemaVersion = FoundHigherVersion;
			Result.Message = FString::Printf(
				TEXT("数据库版本（v%d）高于当前程序支持版本（v%d），拒绝写入并禁止自动降级：%s"),
				FoundHigherVersion, CurrentSchemaVersion, *TargetPath);
		}
		else if (bBusy)
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::LockConflict;
			Result.Message = FString::Printf(TEXT("数据库写入冲突并已回滚（%s）：%s"), *TargetPath, *ErrorMsg);
		}
		else if (bAccessDenied
			|| ErrorMsg.Contains(TEXT("readonly"), ESearchCase::IgnoreCase)
			|| ErrorMsg.Contains(TEXT("只读"), ESearchCase::IgnoreCase)
			|| ErrorMsg.Contains(TEXT("权限"), ESearchCase::IgnoreCase))
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::PathNotWritable;
			Result.Message = FString::Printf(TEXT("目标存储路径无写权限或为只读（%s）：%s"), *TargetPath, *ErrorMsg);
		}
		else
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::TransactionFailed;
			Result.Message = FString::Printf(TEXT("数据库事务失败并已回滚（%s）：%s"), *TargetPath, *ErrorMsg);
		}
		return Result;
	}

	FHeroKillStorageResult RunReadWithConnection(
		bool bInitialized,
		const FHeroKillStoragePaths& Paths,
		const FHeroKillStorageOptions& Options,
		TFunctionRef<void(FSQLiteDatabase&, FHeroKillStorageResult&)> Body)
	{
		FHeroKillStorageResult Result;
		Result.TargetPath = Paths.DatabasePath;
		Result.SupportedSchemaVersion = CurrentSchemaVersion;
		if (!bInitialized)
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::DatabaseOpenFailed;
			Result.Message = TEXT("存储服务尚未初始化");
			return Result;
		}

		FScopedSqliteDb Scoped;
		int32 AttemptsUsed = 0;
		FString OpenErr;
		const EHeroKillOpenProbeStatus OpenStatus = OpenDatabaseWithLockRetry(
			Scoped.Db, Paths.DatabasePath, ESQLiteDatabaseOpenMode::ReadOnly,
			Options.LockRetryCount, Options.LockRetryBaseDelayMs, AttemptsUsed, OpenErr);
		Result.RetryAttemptsUsed = AttemptsUsed;
		if (OpenStatus != EHeroKillOpenProbeStatus::Ok)
		{
			Result.ErrorCode = ProbeStatusToStorageError(OpenStatus);
			Result.Message = OpenErr;
			return Result;
		}

		Body(Scoped.Db, Result);
		return Result;
	}

	FHeroKillStorageResult RunWriteTransactionWithConnection(
		bool bInitialized,
		int32 ActiveVersion,
		const FHeroKillStoragePaths& Paths,
		const FHeroKillStorageOptions& Options,
		bool bRefreshBackupOnCommit,
		TFunctionRef<bool(FSQLiteDatabase&, int32&, bool&, FString&)> Body)
	{
		FHeroKillStorageResult Result;
		Result.TargetPath = Paths.DatabasePath;
		Result.SupportedSchemaVersion = CurrentSchemaVersion;
		if (!bInitialized)
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::DatabaseOpenFailed;
			Result.Message = FString::Printf(TEXT("存储服务尚未初始化，无法写入：%s"), *Paths.DatabasePath);
			return Result;
		}
		if (ActiveVersion > CurrentSchemaVersion)
		{
			return MakeWriteFailureResult(Paths.DatabasePath, false, false, ActiveVersion, 0, TEXT("缓存高版本"));
		}

		FScopedSqliteDb Scoped;
		int32 AttemptsUsed = 0;
		FString OpenErr;
		const EHeroKillOpenProbeStatus OpenStatus = OpenDatabaseWithLockRetry(
			Scoped.Db, Paths.DatabasePath, ESQLiteDatabaseOpenMode::ReadWrite,
			Options.LockRetryCount, Options.LockRetryBaseDelayMs, AttemptsUsed, OpenErr);
		if (OpenStatus != EHeroKillOpenProbeStatus::Ok)
		{
			return MakeWriteFailureResult(
				Paths.DatabasePath,
				OpenStatus == EHeroKillOpenProbeStatus::Locked,
				OpenStatus == EHeroKillOpenProbeStatus::AccessDenied,
				0,
				AttemptsUsed,
				OpenErr);
		}

		int32 TxAttempts = 0;
		bool bBusy = false;
		int32 FoundHigherVersion = 0;
		FString TxError;
		const bool bCommitted = ExecuteWriteTransaction(
			Scoped.Db, Options.LockRetryCount, Options.LockRetryBaseDelayMs, TxAttempts, bBusy, TxError,
			[&](FSQLiteDatabase& TxDb, int32& InOutAttempts, bool& bTxBusy, FString& Err) -> bool
			{
				int32 ActualVersion = 0;
				if (!QuerySchemaVersionInConnection(TxDb, ActualVersion, Err))
				{
					return false;
				}
				if (ActualVersion > CurrentSchemaVersion)
				{
					FoundHigherVersion = ActualVersion;
					Err = FString::Printf(TEXT("检测到库版本 v%d 高于支持版本 v%d"), ActualVersion, CurrentSchemaVersion);
					return false;
				}
				return Body(TxDb, InOutAttempts, bTxBusy, Err);
			});

		AttemptsUsed += TxAttempts;
		if (!bCommitted)
		{
			return MakeWriteFailureResult(Paths.DatabasePath, bBusy, false, FoundHigherVersion, AttemptsUsed, TxError);
		}

		Result.bSuccess = true;
		Result.bPrimaryCommitted = true;
		Result.RetryAttemptsUsed = AttemptsUsed;

		if (bRefreshBackupOnCommit && Options.bAutoBackupOnWrite)
		{
			FString BackupErr;
			if (CreateVerifiedConsistencyBackup(Scoped.Db, Paths, Paths.LatestBackupPath, BackupErr))
			{
				Result.bBackupSucceeded = true;
				Result.BackupUsedPath = Paths.LatestBackupPath;
			}
			else
			{
				Result.bBackupSucceeded = false;
				Result.BackupErrorMessage = BackupErr;
				AppendStorageLog(Paths, TEXT("WARN"), FString::Printf(TEXT("主库已提交，但一致性备份更新失败：%s"), *BackupErr));
			}
		}
		return Result;
	}
}

namespace
{
	FString ResolveStorageRootDir(const FString& InOverrideDir)
	{
		FString Root = InOverrideDir;
		if (Root.IsEmpty())
		{
			FString LocalAppData = FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA"));
			if (LocalAppData.IsEmpty())
			{
				LocalAppData = FPlatformProcess::UserSettingsDir();
			}
			Root = FPaths::Combine(LocalAppData, TEXT("HeroKill"));
		}
		Root = FPaths::ConvertRelativePathToFull(Root);
		FPaths::NormalizeDirectoryName(Root);
		return Root;
	}

	void PopulatePaths(const FString& RootDir, FHeroKillStoragePaths& OutPaths)
	{
		OutPaths.RootDir = RootDir;
		OutPaths.DatabasePath = FPaths::Combine(RootDir, TEXT("player.db"));
		OutPaths.LogsDir = FPaths::Combine(RootDir, TEXT("Logs"));
		OutPaths.BackupsDir = FPaths::Combine(RootDir, TEXT("Backups"));
		OutPaths.LatestBackupPath = FPaths::Combine(OutPaths.BackupsDir, TEXT("player_consistent.db"));
		OutPaths.LogFilePath = FPaths::Combine(OutPaths.LogsDir, TEXT("storage.log"));
		OutPaths.RecoveryMarkerPath = FPaths::Combine(OutPaths.LogsDir, TEXT("recovery_pending.marker"));
	}

	bool EnsureDirectoriesAndCheckWritable(const FHeroKillStoragePaths& Paths, FHeroKillStorageResult& OutFailResult)
	{
		for (const FString& Dir : {Paths.RootDir, Paths.LogsDir, Paths.BackupsDir})
		{
			if (IFileManager::Get().FileExists(*Dir))
			{
				OutFailResult.ErrorCode = EHeroKillStorageErrorCode::DirectoryCreateFailed;
				OutFailResult.TargetPath = Dir;
				OutFailResult.Message = FString::Printf(TEXT("目标存储目录路径被同名文件占用，无法创建目录：%s"), *Dir);
				return false;
			}
			if (!IFileManager::Get().MakeDirectory(*Dir, true) || !IFileManager::Get().DirectoryExists(*Dir))
			{
				OutFailResult.ErrorCode = EHeroKillStorageErrorCode::DirectoryCreateFailed;
				OutFailResult.TargetPath = Dir;
				OutFailResult.Message = FString::Printf(TEXT("创建存储目录失败，请检查父目录权限：%s"), *Dir);
				return false;
			}
		}

		if (!IFileManager::Get().FileExists(*Paths.DatabasePath))
		{
			const FString ProbePath = FPaths::Combine(
				Paths.RootDir,
				FString::Printf(TEXT(".write_probe_%s.tmp"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
			if (!FFileHelper::SaveStringToFile(TEXT("ok"), *ProbePath))
			{
				OutFailResult.ErrorCode = EHeroKillStorageErrorCode::PathNotWritable;
				OutFailResult.TargetPath = Paths.RootDir;
				OutFailResult.Message = FString::Printf(TEXT("存储目录不可写或磁盘写失败：%s"), *Paths.RootDir);
				return false;
			}
			IFileManager::Get().Delete(*ProbePath, false, true);
		}
		return true;
	}
}

FHeroKillStorageService::FHeroKillStorageService()
	: Impl(MakeUnique<FImpl>())
{
}

FHeroKillStorageService::~FHeroKillStorageService() = default;

void FHeroKillStorageService::Close()
{
	Impl->bInitialized = false;
	Impl->ActiveSchemaVersion = 0;
}

bool FHeroKillStorageService::IsOpen() const
{
	return Impl->bInitialized;
}

const FHeroKillStoragePaths& FHeroKillStorageService::GetPaths() const
{
	return Impl->Paths;
}

const FHeroKillStorageOptions& FHeroKillStorageService::GetOptions() const
{
	return Impl->Options;
}

int32 FHeroKillStorageService::GetActiveSchemaVersion() const
{
	return Impl->ActiveSchemaVersion;
}

FHeroKillStorageResult FHeroKillStorageService::OpenOrInitialize(const FHeroKillStorageOptions& InOptions)
{
	using namespace HeroKillStorageInternal;

	Close();
	Impl->Options = InOptions;
	PopulatePaths(ResolveStorageRootDir(InOptions.StorageRootDir), Impl->Paths);

	FHeroKillStorageResult Result;
	Result.TargetPath = Impl->Paths.DatabasePath;
	Result.SupportedSchemaVersion = CurrentSchemaVersion;

	if (!EnsureDirectoriesAndCheckWritable(Impl->Paths, Result))
	{
		return Result;
	}

	bool bDbExists = IFileManager::Get().FileExists(*Impl->Paths.DatabasePath);
	FString PendingCorruptPath;
	if (!bDbExists && ReadPendingRecoveryMarker(Impl->Paths, PendingCorruptPath))
	{
		if (!TryRecoverFromExistingBackups(Impl->Paths, PendingCorruptPath, Result))
		{
			return Result;
		}
		bDbExists = true;
	}

	bool bNeedCreateSchema = !bDbExists;
	bool bNeedPreMigrateBackup = false;
	int32 TotalAttempts = 0;

	if (bDbExists)
	{
		int32 FoundVersion = 0;
		bool bHasAllTables = false;
		FString InspectReason;
		EHeroKillInspectStatus InspectStatus = EHeroKillInspectStatus::IoFailure;

		const int32 ClampedRetries = FMath::Max(0, Impl->Options.LockRetryCount);
		const int32 ClampedBaseMs = FMath::Max(1, Impl->Options.LockRetryBaseDelayMs);
		for (int32 Attempt = 0; Attempt <= ClampedRetries; ++Attempt)
		{
			InspectStatus = InspectDatabaseFile(Impl->Paths.DatabasePath, FoundVersion, bHasAllTables, InspectReason);
			if (InspectStatus == EHeroKillInspectStatus::Locked && Attempt < ClampedRetries)
			{
				++TotalAttempts;
				const float SleepSeconds = static_cast<float>(ClampedBaseMs * (1 << FMath::Min(Attempt, 4))) / 1000.0f;
				FPlatformProcess::Sleep(SleepSeconds);
				continue;
			}
			break;
		}
		Result.FoundSchemaVersion = FoundVersion;
		Result.RetryAttemptsUsed = TotalAttempts;

		if (InspectStatus == EHeroKillInspectStatus::HigherVersion)
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::IncompatibleHigherVersion;
			Result.Message = FString::Printf(
				TEXT("拒绝打开高于当前程序版本的数据库（文件版本 v%d，程序支持 v%d），严禁自动降级：%s"),
				FoundVersion, CurrentSchemaVersion, *Impl->Paths.DatabasePath);
			AppendStorageLog(Impl->Paths, TEXT("ERROR"), Result.Message);
			return Result;
		}
		if (InspectStatus == EHeroKillInspectStatus::Locked)
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::LockConflict;
			Result.Message = InspectReason;
			return Result;
		}
		if (InspectStatus == EHeroKillInspectStatus::AccessDenied)
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::PathNotWritable;
			Result.Message = InspectReason;
			return Result;
		}
		if (InspectStatus == EHeroKillInspectStatus::IoFailure)
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::IoFailure;
			Result.Message = InspectReason;
			return Result;
		}
		if (InspectStatus == EHeroKillInspectStatus::ConfirmedCorrupt)
		{
			if (!PreserveCorruptAndRecover(Impl->Paths, Result))
			{
				return Result;
			}
			// 若恢复来源为校验通过的旧版本迁移前快照（NeedsUpgrade），须衔接后续升级迁移与最新一致性备份刷新。
			if (Result.FoundSchemaVersion < CurrentSchemaVersion)
			{
				bNeedCreateSchema = true;
				bNeedPreMigrateBackup = false;
			}
			else
			{
				Result.FoundSchemaVersion = CurrentSchemaVersion;
				bNeedCreateSchema = false;
			}
		}
		else if (InspectStatus == EHeroKillInspectStatus::NeedsUpgrade)
		{
			bNeedCreateSchema = true;
			bNeedPreMigrateBackup = !Result.bRecoveredFromBackup;
		}
		else
		{
			ClearPendingRecoveryMarker(Impl->Paths);
		}
	}

	const bool bNeedWriteConnection = bNeedCreateSchema || bNeedPreMigrateBackup;
	bool bCanOpenWrite = true;
	if (!bNeedWriteConnection && IFileManager::Get().FileExists(*Impl->Paths.DatabasePath))
	{
		FString WriteProbeErr;
		const EHeroKillOpenProbeStatus WriteProbe = CheckFileMoveable(Impl->Paths.DatabasePath, WriteProbeErr);
		if (WriteProbe == EHeroKillOpenProbeStatus::AccessDenied)
		{
			bCanOpenWrite = false;
		}
	}
	const ESQLiteDatabaseOpenMode OpenMode = bNeedWriteConnection
		? ESQLiteDatabaseOpenMode::ReadWriteCreate
		: (bCanOpenWrite
			? ESQLiteDatabaseOpenMode::ReadWrite
			: ESQLiteDatabaseOpenMode::ReadOnly);

	FScopedSqliteDb Scoped;
	FString OpenErr;
	const EHeroKillOpenProbeStatus OpenStatus = OpenDatabaseWithLockRetry(
		Scoped.Db, Impl->Paths.DatabasePath, OpenMode,
		Impl->Options.LockRetryCount, Impl->Options.LockRetryBaseDelayMs, TotalAttempts, OpenErr);
	if (OpenStatus != EHeroKillOpenProbeStatus::Ok)
	{
		Result.RetryAttemptsUsed = TotalAttempts;
		Result.ErrorCode = ProbeStatusToStorageError(OpenStatus);
		Result.Message = FString::Printf(TEXT("打开主数据库失败（%s）：%s"), *Impl->Paths.DatabasePath, *OpenErr);
		AppendStorageLog(Impl->Paths, TEXT("ERROR"), Result.Message);
		return Result;
	}

	if (bNeedPreMigrateBackup)
	{
		const FString PreMigratePath = FPaths::Combine(
			Impl->Paths.BackupsDir,
			FString::Printf(TEXT("player_premigrate_v%d_%s.db"), Result.FoundSchemaVersion, *MakeFileTimestamp()));
		FString PreBackupErr;
		if (!CreateVerifiedConsistencyBackup(
			Scoped.Db,
			Impl->Paths,
			PreMigratePath,
			PreBackupErr,
			/*bAllowExpectedOlderVersion=*/true,
			Result.FoundSchemaVersion))
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::TransactionFailed;
			Result.Message = FString::Printf(TEXT("升级迁移前创建一致性备份失败，已中止升级：%s"), *PreBackupErr);
			return Result;
		}
	}

	if (bNeedCreateSchema)
	{
		int32 TxAttempts = 0;
		bool bBusy = false;
		int32 FoundHigherVersion = 0;
		FString InitError;
		if (!InitializeV1SchemaAndSeed(
			Scoped.Db, Impl->Options.LockRetryCount, Impl->Options.LockRetryBaseDelayMs,
			TxAttempts, bBusy, FoundHigherVersion, InitError))
		{
			return MakeWriteFailureResult(
				Impl->Paths.DatabasePath, bBusy, false, FoundHigherVersion, TotalAttempts + TxAttempts, InitError);
		}
		TotalAttempts += TxAttempts;
		Result.FoundSchemaVersion = CurrentSchemaVersion;
	}

	const bool bShouldRefreshBackup = bNeedCreateSchema
		|| Result.bRecoveredFromBackup
		|| (bCanOpenWrite && !IFileManager::Get().FileExists(*Impl->Paths.LatestBackupPath));
	if (bShouldRefreshBackup)
	{
		FString BackupErr;
		if (CreateVerifiedConsistencyBackup(Scoped.Db, Impl->Paths, Impl->Paths.LatestBackupPath, BackupErr))
		{
			Result.bBackupSucceeded = true;
			if (!Result.bRecoveredFromBackup)
			{
				Result.BackupUsedPath = Impl->Paths.LatestBackupPath;
			}
		}
		else
		{
			Result.bBackupSucceeded = false;
			Result.BackupErrorMessage = BackupErr;
			AppendStorageLog(Impl->Paths, TEXT("WARN"), FString::Printf(TEXT("初始化后生成一致性备份失败：%s"), *BackupErr));
		}
	}

	Impl->bInitialized = true;
	Impl->ActiveSchemaVersion = CurrentSchemaVersion;
	Result.bSuccess = true;
	Result.bPrimaryCommitted = bNeedCreateSchema;
	Result.RetryAttemptsUsed = TotalAttempts;
	if (Result.bRecoveredFromBackup)
	{
		Result.ErrorCode = EHeroKillStorageErrorCode::DatabaseCorruptRecovered;
		Result.Message = FString::Printf(
			TEXT("主库损坏已自动从备份恢复（保留坏库：%s，使用备份：%s）"),
			*Result.PreservedCorruptPath, *Result.BackupUsedPath);
	}
	else
	{
		Result.ErrorCode = EHeroKillStorageErrorCode::None;
		Result.Message = TEXT("V1 数据库就绪");
	}
	return Result;
}

FHeroKillStorageResult FHeroKillStorageService::GetSnapshotInfo(FHeroKillStorageSnapshotInfo& OutInfo)
{
	return HeroKillStorageInternal::RunReadWithConnection(
		Impl->bInitialized, Impl->Paths, Impl->Options,
		[&OutInfo](FSQLiteDatabase& Db, FHeroKillStorageResult& Result)
		{
			FString Err;
			if (!HeroKillStorageInternal::QuerySnapshotInfo(Db, OutInfo, Err))
			{
				Result.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
				Result.Message = Err;
				return;
			}
			Result.FoundSchemaVersion = OutInfo.SchemaVersion;
			Result.bSuccess = true;
		});
}

FHeroKillStorageResult FHeroKillStorageService::SaveSetting(const FString& Key, const FString& Value)
{
	using namespace HeroKillStorageInternal;

	if (Key.IsEmpty())
	{
		FHeroKillStorageResult Result;
		Result.TargetPath = Impl->Paths.DatabasePath;
		Result.SupportedSchemaVersion = SupportedSchemaVersion;
		Result.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
		Result.Message = TEXT("配置键不能为空");
		return Result;
	}
	// S27-R1-06：禁止公开设置接口写入或解除内部迁移只读保护键。
	if (Key.TrimStartAndEnd().Equals(TEXT("LegacyV1ReadOnly"), ESearchCase::IgnoreCase))
	{
		FHeroKillStorageResult Result;
		Result.TargetPath = Impl->Paths.DatabasePath;
		Result.SupportedSchemaVersion = SupportedSchemaVersion;
		Result.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
		Result.Message = TEXT("LegacyV1ReadOnly 为内部迁移只读保护标记，禁止通过设置接口修改");
		return Result;
	}

	FHeroKillStorageResult Result = RunWriteTransactionWithConnection(
		Impl->bInitialized, Impl->ActiveSchemaVersion, Impl->Paths, Impl->Options, true,
		[&](FSQLiteDatabase& TxDb, int32& InOutAttempts, bool& bTxBusy, FString& Err) -> bool
		{
			FSQLitePreparedStatement Stmt = TxDb.PrepareStatement(
				TEXT("INSERT INTO GameSettings (SettingKey, SettingValue, UpdatedAt) VALUES ($k, $v, $ts) "
					"ON CONFLICT(SettingKey) DO UPDATE SET SettingValue = excluded.SettingValue, UpdatedAt = excluded.UpdatedAt;"));
			if (!Stmt.IsValid()
				|| !Stmt.SetBindingValueByName(TEXT("$k"), Key)
				|| !Stmt.SetBindingValueByName(TEXT("$v"), Value)
				|| !Stmt.SetBindingValueByName(TEXT("$ts"), MakeUtcIsoTimestamp()))
			{
				Err = TxDb.GetLastError();
				return false;
			}
			return StepStatementWithRetry(
				Stmt, Impl->Options.LockRetryCount, Impl->Options.LockRetryBaseDelayMs, InOutAttempts, bTxBusy, Err, TxDb);
		});
	if (Result.bSuccess)
	{
		Result.Message = Result.BackupErrorMessage.IsEmpty()
			? TEXT("设置保存成功")
			: FString::Printf(TEXT("设置已保存至主库，但一致性备份更新失败：%s"), *Result.BackupErrorMessage);
	}
	return Result;
}

FHeroKillStorageResult FHeroKillStorageService::LoadSetting(const FString& Key, FString& OutValue)
{
	OutValue.Reset();
	return HeroKillStorageInternal::RunReadWithConnection(
		Impl->bInitialized, Impl->Paths, Impl->Options,
		[&](FSQLiteDatabase& Db, FHeroKillStorageResult& ReadResult)
		{
			FSQLitePreparedStatement Stmt = Db.PrepareStatement(
				TEXT("SELECT SettingValue FROM GameSettings WHERE SettingKey = $k;"));
			if (!Stmt.IsValid() || !Stmt.SetBindingValueByName(TEXT("$k"), Key))
			{
				ReadResult.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
				ReadResult.Message = Db.GetLastError();
				return;
			}

			bool bFound = false;
			const int64 Rows = Stmt.Execute([&](const FSQLitePreparedStatement& Row)
			{
				Row.GetColumnValueByIndex(0, OutValue);
				bFound = true;
				return ESQLitePreparedStatementExecuteRowResult::Stop;
			});
			if (Rows == INDEX_NONE)
			{
				ReadResult.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
				ReadResult.Message = Db.GetLastError();
				return;
			}
			if (!bFound)
			{
				ReadResult.ErrorCode = EHeroKillStorageErrorCode::NotFound;
				ReadResult.Message = FString::Printf(TEXT("未找到配置项 %s"), *Key);
				return;
			}
			ReadResult.bSuccess = true;
		});
}

FHeroKillStorageResult FHeroKillStorageService::CreateVerifiedBackup()
{
	using namespace HeroKillStorageInternal;

	FHeroKillStorageResult Result;
	Result.TargetPath = Impl->Paths.LatestBackupPath;
	Result.SupportedSchemaVersion = SupportedSchemaVersion;
	if (!Impl->bInitialized)
	{
		Result.ErrorCode = EHeroKillStorageErrorCode::DatabaseOpenFailed;
		Result.Message = TEXT("存储服务尚未初始化");
		return Result;
	}
	if (Impl->ActiveSchemaVersion > CurrentSchemaVersion)
	{
		return MakeWriteFailureResult(Impl->Paths.DatabasePath, false, false, Impl->ActiveSchemaVersion, 0, TEXT("缓存高版本"));
	}

	FScopedSqliteDb Scoped;
	int32 AttemptsUsed = 0;
	FString OpenErr;
	const EHeroKillOpenProbeStatus OpenStatus = OpenDatabaseWithLockRetry(
		Scoped.Db, Impl->Paths.DatabasePath, ESQLiteDatabaseOpenMode::ReadWrite,
		Impl->Options.LockRetryCount, Impl->Options.LockRetryBaseDelayMs, AttemptsUsed, OpenErr);
	if (OpenStatus != EHeroKillOpenProbeStatus::Ok)
	{
		return MakeWriteFailureResult(
			Impl->Paths.DatabasePath,
			OpenStatus == EHeroKillOpenProbeStatus::Locked,
			OpenStatus == EHeroKillOpenProbeStatus::AccessDenied,
			0,
			AttemptsUsed,
			OpenErr);
	}

	int32 ActualVersion = 0;
	FString VerErr;
	if (!QuerySchemaVersionInConnection(Scoped.Db, ActualVersion, VerErr))
	{
		Result.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
		Result.Message = VerErr;
		return Result;
	}
	if (ActualVersion > CurrentSchemaVersion)
	{
		return MakeWriteFailureResult(Impl->Paths.DatabasePath, false, false, ActualVersion, AttemptsUsed, TEXT("检测到高版本"));
	}

	FString BackupErr;
	if (!CreateVerifiedConsistencyBackup(Scoped.Db, Impl->Paths, Impl->Paths.LatestBackupPath, BackupErr))
	{
		Result.ErrorCode = IFileManager::Get().IsReadOnly(*Impl->Paths.LatestBackupPath)
			? EHeroKillStorageErrorCode::PathNotWritable
			: EHeroKillStorageErrorCode::TransactionFailed;
		Result.bBackupSucceeded = false;
		Result.BackupErrorMessage = BackupErr;
		Result.Message = BackupErr;
		return Result;
	}
	Result.bSuccess = true;
	Result.bBackupSucceeded = true;
	Result.RetryAttemptsUsed = AttemptsUsed;
	Result.BackupUsedPath = Impl->Paths.LatestBackupPath;
	Result.Message = TEXT("已生成并校验一致性备份");
	return Result;
}

FHeroKillStorageResult FHeroKillStorageService::ResetAndCreateFreshDatabase(const FHeroKillStorageOptions& InOptions)
{
	using namespace HeroKillStorageInternal;

	Close();
	FHeroKillStoragePaths Paths;
	PopulatePaths(ResolveStorageRootDir(InOptions.StorageRootDir), Paths);

	FHeroKillStorageResult Result;
	Result.TargetPath = Paths.DatabasePath;
	Result.SupportedSchemaVersion = CurrentSchemaVersion;
	if (!EnsureDirectoriesAndCheckWritable(Paths, Result))
	{
		return Result;
	}

	const FString Timestamp = MakeFileTimestamp();
	const bool bHasPrimaryDb = IFileManager::Get().FileExists(*Paths.DatabasePath);
	const bool bHasLatestBackup = IFileManager::Get().FileExists(*Paths.LatestBackupPath);
	FString SavedPendingMarkerContent;
	const bool bHadPendingMarker = ReadPendingRecoveryMarker(Paths, SavedPendingMarkerContent);

	// 阶段 1：先完整预检旧主库、旧备份与待恢复标记，任一项受阻即中止重置，确保未移动任何活动文件。
	if (bHasPrimaryDb)
	{
		int32 FoundVersion = 0;
		bool bHasTables = false;
		FString InspectReason;
		const EHeroKillInspectStatus InspectStatus = InspectDatabaseFile(Paths.DatabasePath, FoundVersion, bHasTables, InspectReason);
		if (InspectStatus == EHeroKillInspectStatus::HigherVersion || FoundVersion > CurrentSchemaVersion)
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::IncompatibleHigherVersion;
			Result.FoundSchemaVersion = FoundVersion;
			Result.Message = TEXT("拒绝重置高于当前程序版本的数据库，以防丢失高版本数据");
			return Result;
		}
		if (InspectStatus == EHeroKillInspectStatus::Locked)
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::LockConflict;
			Result.Message = InspectReason;
			return Result;
		}
		if (InspectStatus == EHeroKillInspectStatus::AccessDenied)
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::PathNotWritable;
			Result.Message = InspectReason;
			return Result;
		}
		if (InspectStatus == EHeroKillInspectStatus::IoFailure)
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::IoFailure;
			Result.Message = InspectReason;
			return Result;
		}

		FString ProbeErr;
		const EHeroKillOpenProbeStatus Probe = CheckFileMoveable(Paths.DatabasePath, ProbeErr);
		if (Probe != EHeroKillOpenProbeStatus::Ok)
		{
			Result.ErrorCode = ProbeStatusToStorageError(Probe);
			Result.TargetPath = Paths.DatabasePath;
			Result.Message = FString::Printf(TEXT("无法归档旧主库（已停止重置并保留旧主库与备份）：%s"), *ProbeErr);
			return Result;
		}
	}

	if (bHasLatestBackup)
	{
		FString BackupProbeErr;
		const EHeroKillOpenProbeStatus BackupProbe = CheckFileMoveable(Paths.LatestBackupPath, BackupProbeErr);
		if (BackupProbe != EHeroKillOpenProbeStatus::Ok)
		{
			Result.ErrorCode = ProbeStatusToStorageError(BackupProbe);
			Result.TargetPath = Paths.LatestBackupPath;
			Result.Message = FString::Printf(TEXT("无法归档旧备份（已停止重置并保留活动主库与备份）：%s"), *BackupProbeErr);
			return Result;
		}
	}

	if (IFileManager::Get().DirectoryExists(*Paths.RecoveryMarkerPath))
	{
		Result.ErrorCode = EHeroKillStorageErrorCode::PathNotWritable;
		Result.TargetPath = Paths.RecoveryMarkerPath;
		Result.Message = FString::Printf(TEXT("待恢复标记路径被同名目录占用，无法重置：%s"), *Paths.RecoveryMarkerPath);
		return Result;
	}
	if (IFileManager::Get().FileExists(*Paths.RecoveryMarkerPath))
	{
		FString MarkerProbeErr;
		const EHeroKillOpenProbeStatus MarkerProbe = CheckFileMoveable(Paths.RecoveryMarkerPath, MarkerProbeErr);
		if (MarkerProbe != EHeroKillOpenProbeStatus::Ok)
		{
			Result.ErrorCode = ProbeStatusToStorageError(MarkerProbe);
			Result.TargetPath = Paths.RecoveryMarkerPath;
			Result.Message = FString::Printf(TEXT("无法清理待恢复标记（已停止重置并保留原状态）：%s"), *MarkerProbeErr);
			return Result;
		}
	}

	// 阶段 2：按顺序归档旧主库与旧备份，若后续步骤失败则回滚已归档文件，保持活动路径完好可用。
	FString ArchivedOldPath;
	FString ArchivedBackupPath;

	// 统一回滚助手：归档旧档或新建库事务失败时，将已移出的主库、备份与原待恢复标记恢复回活动路径；若恢复本身失败，明确上报并保留可追踪归档。
	auto RollbackArchivedState = [&](FHeroKillStorageResult& TargetResult, const FString& FailurePrefix, bool bRemovePartialNewDb)
	{
		TArray<FString> RestoreErrors;
		FString RemainingArchivePath;

		if (bRemovePartialNewDb && IFileManager::Get().FileExists(*Paths.DatabasePath))
		{
			if (!IFileManager::Get().Delete(*Paths.DatabasePath, false, true))
			{
				RestoreErrors.Add(FString::Printf(TEXT("无法清理未提交的新库残留：%s"), *Paths.DatabasePath));
			}
		}

		if (!ArchivedOldPath.IsEmpty() && IFileManager::Get().FileExists(*ArchivedOldPath))
		{
			if (!IFileManager::Get().Move(*Paths.DatabasePath, *ArchivedOldPath, true, true))
			{
				RestoreErrors.Add(FString::Printf(TEXT("恢复原主库失败，已保留归档：%s"), *ArchivedOldPath));
				RemainingArchivePath = ArchivedOldPath;
			}
		}

		if (!ArchivedBackupPath.IsEmpty() && IFileManager::Get().FileExists(*ArchivedBackupPath))
		{
			if (!IFileManager::Get().Move(*Paths.LatestBackupPath, *ArchivedBackupPath, true, true))
			{
				RestoreErrors.Add(FString::Printf(TEXT("恢复原备份失败，已保留归档：%s"), *ArchivedBackupPath));
				if (RemainingArchivePath.IsEmpty())
				{
					RemainingArchivePath = ArchivedBackupPath;
				}
			}
		}

		if (bHadPendingMarker && !IFileManager::Get().FileExists(*Paths.RecoveryMarkerPath))
		{
			FString RestoreMarkerErr;
			if (!WritePendingRecoveryMarker(Paths, SavedPendingMarkerContent, RestoreMarkerErr))
			{
				RestoreErrors.Add(FString::Printf(TEXT("恢复原待恢复标记失败：%s"), *RestoreMarkerErr));
			}
		}

		if (RestoreErrors.IsEmpty())
		{
			TargetResult.PreservedCorruptPath.Reset();
			TargetResult.Message = FString::Printf(TEXT("%s（已将原主库、备份与待恢复状态恢复回活动路径）"), *FailurePrefix);
		}
		else
		{
			TargetResult.PreservedCorruptPath = RemainingArchivePath;
			TargetResult.Message = FString::Printf(
				TEXT("%s；但恢复原位时出现异常（%s）"),
				*FailurePrefix,
				*FString::Join(RestoreErrors, TEXT("；")));
		}
		AppendStorageLog(Paths, TEXT("ERROR"), TargetResult.Message);
	};

	if (bHasPrimaryDb)
	{
		ArchivedOldPath = FPaths::Combine(
			Paths.LogsDir,
			FString::Printf(TEXT("player.archived_before_reset_%s.db"), *Timestamp));
		if (!IFileManager::Get().Move(*ArchivedOldPath, *Paths.DatabasePath, true, true))
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::PathNotWritable;
			Result.TargetPath = Paths.DatabasePath;
			Result.Message = FString::Printf(TEXT("无法归档旧主库（已停止重置并保留旧主库与备份）：%s"), *Paths.DatabasePath);
			return Result;
		}
		Result.PreservedCorruptPath = ArchivedOldPath;
	}

	if (bHasLatestBackup)
	{
		ArchivedBackupPath = FPaths::Combine(
			Paths.LogsDir,
			FString::Printf(TEXT("backup.archived_before_reset_%s.db"), *Timestamp));
		if (!IFileManager::Get().Move(*ArchivedBackupPath, *Paths.LatestBackupPath, true, true))
		{
			Result.ErrorCode = EHeroKillStorageErrorCode::PathNotWritable;
			Result.TargetPath = Paths.LatestBackupPath;
			RollbackArchivedState(
				Result,
				FString::Printf(TEXT("无法归档旧备份：%s"), *Paths.LatestBackupPath),
				/*bRemovePartialNewDb=*/false);
			return Result;
		}
	}

	FString ClearMarkerErr;
	if (!ClearPendingRecoveryMarker(Paths, &ClearMarkerErr))
	{
		Result.ErrorCode = EHeroKillStorageErrorCode::PathNotWritable;
		Result.TargetPath = Paths.RecoveryMarkerPath;
		RollbackArchivedState(
			Result,
			FString::Printf(TEXT("清理待恢复标记失败：%s"), *ClearMarkerErr),
			/*bRemovePartialNewDb=*/false);
		return Result;
	}

	// 阶段 3：初始化新库；若建库或初始事务失败，必须清理未提交新库并恢复原主库、备份与待恢复标记至活动路径。
	FHeroKillStorageResult InitResult = OpenOrInitialize(InOptions);
	if (!InitResult.bSuccess)
	{
		Close();
		RollbackArchivedState(
			InitResult,
			FString::Printf(TEXT("重置后创建新库失败：%s"), *InitResult.Message),
			/*bRemovePartialNewDb=*/true);
		return InitResult;
	}
	return InitResult;
}
