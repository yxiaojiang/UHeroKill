// 版权与工程归属：HeroKill
// 职责：实现数据库文件访问分流、锁重试打开、启动完整性体检、原子备份替换及坏库现场保留恢复。
// 依赖：HeroKillStorageInternal.h、UE HAL 与 Windows ReplaceFileW。
// 生命周期边界：所有局部连接通过 FScopedSqliteDb 确保退出前关闭，锁或权限错误期间绝不搬移或覆盖原库。

#include "Storage/HeroKillStorageInternal.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <WinBase.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace HeroKillStorageInternal
{
	namespace
	{
		EHeroKillOpenProbeStatus ClassifyOsError(uint32 OsErr)
		{
#if PLATFORM_WINDOWS
			if (OsErr == ERROR_SHARING_VIOLATION || OsErr == ERROR_LOCK_VIOLATION)
			{
				return EHeroKillOpenProbeStatus::Locked;
			}
			if (OsErr == ERROR_ACCESS_DENIED || OsErr == ERROR_WRITE_PROTECT)
			{
				return EHeroKillOpenProbeStatus::AccessDenied;
			}
#endif
			return EHeroKillOpenProbeStatus::IoFailure;
		}

		EHeroKillOpenProbeStatus ClassifySqliteErrorText(const FString& LastErr)
		{
			if (LastErr.Contains(TEXT("busy"), ESearchCase::IgnoreCase)
				|| LastErr.Contains(TEXT("locked"), ESearchCase::IgnoreCase))
			{
				return EHeroKillOpenProbeStatus::Locked;
			}
			if (LastErr.Contains(TEXT("readonly"), ESearchCase::IgnoreCase)
				|| LastErr.Contains(TEXT("permission"), ESearchCase::IgnoreCase)
				|| LastErr.Contains(TEXT("access"), ESearchCase::IgnoreCase))
			{
				return EHeroKillOpenProbeStatus::AccessDenied;
			}
			return EHeroKillOpenProbeStatus::IoFailure;
		}

		EHeroKillInspectStatus ClassifySqliteInspectError(const FString& LastErr)
		{
			if (LastErr.Contains(TEXT("busy"), ESearchCase::IgnoreCase)
				|| LastErr.Contains(TEXT("locked"), ESearchCase::IgnoreCase))
			{
				return EHeroKillInspectStatus::Locked;
			}
			if (LastErr.Contains(TEXT("permission"), ESearchCase::IgnoreCase)
				|| LastErr.Contains(TEXT("access"), ESearchCase::IgnoreCase)
				|| LastErr.Contains(TEXT("readonly"), ESearchCase::IgnoreCase)
				|| LastErr.Contains(TEXT("authorization"), ESearchCase::IgnoreCase))
			{
				return EHeroKillInspectStatus::AccessDenied;
			}
			// 仅当 SQLite 明确报告文件结构损坏或非合法数据库时，才归类为确认损坏并允许进入搬库恢复。
			if (LastErr.Contains(TEXT("malformed"), ESearchCase::IgnoreCase)
				|| LastErr.Contains(TEXT("not a database"), ESearchCase::IgnoreCase)
				|| LastErr.Contains(TEXT("corrupt"), ESearchCase::IgnoreCase))
			{
				return EHeroKillInspectStatus::ConfirmedCorrupt;
			}
			return EHeroKillInspectStatus::IoFailure;
		}

		EHeroKillOpenProbeStatus ProbeFileForMode(
			IPlatformFile& PlatformFile,
			const FString& FilePath,
			ESQLiteDatabaseOpenMode OpenMode,
			uint32& OutOsErr)
		{
			OutOsErr = 0;
			if (!PlatformFile.FileExists(*FilePath))
			{
				return EHeroKillOpenProbeStatus::Ok;
			}

			const bool bReadOnlyAttr = PlatformFile.IsReadOnly(*FilePath);
			if (OpenMode == ESQLiteDatabaseOpenMode::ReadOnly)
			{
				// 真实只读探测严禁申请写权限；不启用 bAllowWrite 以便在另一连接持写锁时稳定返回共享冲突。
				IFileHandle* ReadHandle = PlatformFile.OpenRead(*FilePath, /*bAllowWrite=*/false);
				if (ReadHandle == nullptr)
				{
					OutOsErr = FPlatformMisc::GetLastError();
					return ClassifyOsError(OutOsErr);
				}
				delete ReadHandle;
				return EHeroKillOpenProbeStatus::Ok;
			}

			if (bReadOnlyAttr)
			{
#if PLATFORM_WINDOWS
				OutOsErr = ERROR_ACCESS_DENIED;
#endif
				return EHeroKillOpenProbeStatus::AccessDenied;
			}

			IFileHandle* WriteHandle = PlatformFile.OpenWrite(*FilePath, /*bAppend=*/true, /*bAllowRead=*/true);
			if (WriteHandle != nullptr)
			{
				delete WriteHandle;
				return EHeroKillOpenProbeStatus::Ok;
			}
			OutOsErr = FPlatformMisc::GetLastError();
			return ClassifyOsError(OutOsErr);
		}
	}

	EHeroKillOpenProbeStatus CheckFileMoveable(const FString& FilePath, FString& OutError)
	{
		uint32 OsErr = 0;
		const EHeroKillOpenProbeStatus Status = ProbeFileForMode(
			FPlatformFileManager::Get().GetPlatformFile(),
			FilePath,
			ESQLiteDatabaseOpenMode::ReadWrite,
			OsErr);
		if (Status == EHeroKillOpenProbeStatus::Locked)
		{
			OutError = FString::Printf(TEXT("文件正被另一连接占用（OS 错误码 %u）：%s"), OsErr, *FilePath);
		}
		else if (Status == EHeroKillOpenProbeStatus::AccessDenied)
		{
			OutError = FString::Printf(TEXT("文件只读或无写入权限（OS 错误码 %u）：%s"), OsErr, *FilePath);
		}
		else if (Status == EHeroKillOpenProbeStatus::IoFailure)
		{
			OutError = FString::Printf(TEXT("文件访问发生 I/O 故障（OS 错误码 %u）：%s"), OsErr, *FilePath);
		}
		return Status;
	}

	EHeroKillOpenProbeStatus OpenDatabaseWithLockRetry(
		FSQLiteDatabase& Db,
		const FString& DbPath,
		ESQLiteDatabaseOpenMode OpenMode,
		int32 MaxRetries,
		int32 BaseDelayMs,
		int32& InOutAttemptsUsed,
		FString& OutError)
	{
		EnsureReadOnlyCompatibleVfsRegistered();

		const int32 ClampedRetries = FMath::Max(0, MaxRetries);
		const int32 ClampedBaseMs = FMath::Max(1, BaseDelayMs);
		IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();

		for (int32 Attempt = 0; Attempt <= ClampedRetries; ++Attempt)
		{
			uint32 OsErr = 0;
			const EHeroKillOpenProbeStatus Probe = ProbeFileForMode(PlatformFile, DbPath, OpenMode, OsErr);
			if (Probe == EHeroKillOpenProbeStatus::AccessDenied)
			{
				OutError = FString::Printf(TEXT("目标路径或文件无访问/写入权限（OS 错误码 %u）：%s"), OsErr, *DbPath);
				return EHeroKillOpenProbeStatus::AccessDenied;
			}
			if (Probe == EHeroKillOpenProbeStatus::IoFailure)
			{
				OutError = FString::Printf(TEXT("访问数据库文件发生 I/O 故障（OS 错误码 %u）：%s"), OsErr, *DbPath);
				return EHeroKillOpenProbeStatus::IoFailure;
			}
			if (Probe == EHeroKillOpenProbeStatus::Locked)
			{
				if (Attempt < ClampedRetries)
				{
					++InOutAttemptsUsed;
					const float SleepSeconds = static_cast<float>(ClampedBaseMs * (1 << FMath::Min(Attempt, 4))) / 1000.0f;
					FPlatformProcess::Sleep(SleepSeconds);
					continue;
				}
				OutError = FString::Printf(TEXT("数据库正被另一连接占用（已退避重试 %d 次）"), InOutAttemptsUsed);
				return EHeroKillOpenProbeStatus::Locked;
			}

			if (Db.Open(*DbPath, OpenMode))
			{
				if (OpenMode == ESQLiteDatabaseOpenMode::ReadOnly)
				{
					if (Db.Execute(TEXT("PRAGMA busy_timeout = 0;")) && Db.Execute(TEXT("PRAGMA foreign_keys = ON;")))
					{
						return EHeroKillOpenProbeStatus::Ok;
					}
					OutError = FString::Printf(TEXT("配置只读连接参数失败：%s"), *Db.GetLastError());
					Db.Close();
					return EHeroKillOpenProbeStatus::IoFailure;
				}
				if (ConfigureConnectionPragmas(Db, OutError))
				{
					return EHeroKillOpenProbeStatus::Ok;
				}
				Db.Close();
				return EHeroKillOpenProbeStatus::IoFailure;
			}

			const uint32 OpenOsErr = FPlatformMisc::GetLastError();
			const FString LastErr = Db.GetLastError();
			EHeroKillOpenProbeStatus Classified = ClassifyOsError(OpenOsErr);
			if (Classified == EHeroKillOpenProbeStatus::IoFailure)
			{
				Classified = ClassifySqliteErrorText(LastErr);
			}
			if (Classified == EHeroKillOpenProbeStatus::Locked && Attempt < ClampedRetries)
			{
				++InOutAttemptsUsed;
				const float SleepSeconds = static_cast<float>(ClampedBaseMs * (1 << FMath::Min(Attempt, 4))) / 1000.0f;
				FPlatformProcess::Sleep(SleepSeconds);
				continue;
			}
			OutError = FString::Printf(TEXT("%s（OS 错误码 %u）"), *LastErr, OpenOsErr);
			return Classified;
		}
		return EHeroKillOpenProbeStatus::IoFailure;
	}

	EHeroKillInspectStatus InspectDatabaseFile(
		const FString& FilePath,
		int32& OutFoundSchemaVersion,
		bool& OutHasAllV1Tables,
		FString& OutReason)
	{
		OutFoundSchemaVersion = 0;
		OutHasAllV1Tables = false;

		IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
		uint32 ProbeOsErr = 0;
		const EHeroKillOpenProbeStatus ReadProbe = ProbeFileForMode(PlatformFile, FilePath, ESQLiteDatabaseOpenMode::ReadOnly, ProbeOsErr);
		if (ReadProbe == EHeroKillOpenProbeStatus::Locked)
		{
			OutReason = FString::Printf(TEXT("数据库文件正被另一连接占用（OS 错误码 %u）：%s"), ProbeOsErr, *FilePath);
			return EHeroKillInspectStatus::Locked;
		}
		if (ReadProbe == EHeroKillOpenProbeStatus::AccessDenied)
		{
			OutReason = FString::Printf(TEXT("无权限读取或打开数据库文件（OS 错误码 %u）：%s"), ProbeOsErr, *FilePath);
			return EHeroKillInspectStatus::AccessDenied;
		}
		if (ReadProbe == EHeroKillOpenProbeStatus::IoFailure)
		{
			OutReason = FString::Printf(TEXT("读取数据库文件发生 I/O 故障（OS 错误码 %u）：%s"), ProbeOsErr, *FilePath);
			return EHeroKillInspectStatus::IoFailure;
		}

		const int64 FileSize = IFileManager::Get().FileSize(*FilePath);
		if (FileSize < 0)
		{
			const uint32 Err = FPlatformMisc::GetLastError();
			const EHeroKillOpenProbeStatus Cls = ClassifyOsError(Err);
			OutReason = FString::Printf(TEXT("查询数据库文件大小失败（OS 错误码 %u）：%s"), Err, *FilePath);
			if (Cls == EHeroKillOpenProbeStatus::Locked) return EHeroKillInspectStatus::Locked;
			if (Cls == EHeroKillOpenProbeStatus::AccessDenied) return EHeroKillInspectStatus::AccessDenied;
			return EHeroKillInspectStatus::IoFailure;
		}
		if (FileSize < 100)
		{
			OutReason = TEXT("数据库文件为空或长度不足（小于 SQLite 100 字节文件头）");
			return EHeroKillInspectStatus::ConfirmedCorrupt;
		}

		{
			TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*FilePath));
			if (!Reader.IsValid())
			{
				const uint32 Err = FPlatformMisc::GetLastError();
				const EHeroKillOpenProbeStatus Cls = ClassifyOsError(Err);
				OutReason = FString::Printf(TEXT("读取数据库文件头失败（OS 错误码 %u）：%s"), Err, *FilePath);
				if (Cls == EHeroKillOpenProbeStatus::Locked) return EHeroKillInspectStatus::Locked;
				if (Cls == EHeroKillOpenProbeStatus::AccessDenied) return EHeroKillInspectStatus::AccessDenied;
				return EHeroKillInspectStatus::IoFailure;
			}
			uint8 Header[16] = {};
			Reader->Serialize(Header, 16);
			if (Reader->IsError())
			{
				OutReason = FString::Printf(TEXT("序列化读取文件头时发生 I/O 错误：%s"), *FilePath);
				return EHeroKillInspectStatus::IoFailure;
			}
			static const char ExpectedMagic[16] = {
				'S','Q','L','i','t','e',' ','f','o','r','m','a','t',' ','3','\0'
			};
			if (FMemory::Memcmp(Header, ExpectedMagic, 16) != 0)
			{
				OutReason = TEXT("数据库文件头魔数校验失败（非合法 SQLite 3 文件）");
				return EHeroKillInspectStatus::ConfirmedCorrupt;
			}
		}

		ResetThreadReadVfsIoError();
		FScopedSqliteDb Scoped;
		int32 IgnoredAttempts = 0;
		FString OpenErr;
		const EHeroKillOpenProbeStatus DbProbe = OpenDatabaseWithLockRetry(
			Scoped.Db, FilePath, ESQLiteDatabaseOpenMode::ReadOnly, 0, 1, IgnoredAttempts, OpenErr);
		if (DbProbe != EHeroKillOpenProbeStatus::Ok)
		{
			OutReason = OpenErr;
			if (DbProbe == EHeroKillOpenProbeStatus::Locked) return EHeroKillInspectStatus::Locked;
			if (DbProbe == EHeroKillOpenProbeStatus::AccessDenied) return EHeroKillInspectStatus::AccessDenied;
			return EHeroKillInspectStatus::IoFailure;
		}

		bool bQuickCheckOk = false;
		FString QuickCheckDiagnostic;
		{
			FSQLitePreparedStatement QuickStmt = Scoped.Db.PrepareStatement(TEXT("PRAGMA quick_check;"));
			if (!QuickStmt.IsValid())
			{
				const FString LastErr = Scoped.Db.GetLastError();
				OutReason = FString::Printf(TEXT("准备完整性校验（quick_check）失败：%s"), *LastErr);
				return ClassifySqliteInspectError(LastErr);
			}
			const int64 QuickRes = QuickStmt.Execute(
				[&bQuickCheckOk, &QuickCheckDiagnostic](const FSQLitePreparedStatement& Stmt)
				{
					FString RowText;
					if (Stmt.GetColumnValueByIndex(0, RowText))
					{
						if (RowText.Equals(TEXT("ok"), ESearchCase::IgnoreCase))
						{
							bQuickCheckOk = true;
							return ESQLitePreparedStatementExecuteRowResult::Continue;
						}
						bQuickCheckOk = false;
						QuickCheckDiagnostic = RowText;
						return ESQLitePreparedStatementExecuteRowResult::Stop;
					}
					return ESQLitePreparedStatementExecuteRowResult::Continue;
				});
			if (QuickRes == INDEX_NONE)
			{
				const FString LastErr = Scoped.Db.GetLastError();
				OutReason = FString::Printf(TEXT("执行完整性校验（quick_check）失败：%s"), *LastErr);
				return ClassifySqliteInspectError(LastErr);
			}
		}
		if (!bQuickCheckOk)
		{
			// 若底层只读 VFS 在本次体检中实际返回了 SQLITE_IOERR_*，绝不能将其误判为文件损坏并触发搬库。
			const int32 VfsIoErr = GetThreadReadVfsIoError();
			if (VfsIoErr != 0)
			{
				OutReason = FString::Printf(
					TEXT("完整性校验期间底层只读 VFS 发生 I/O 故障（SQLite I/O 码 %d）：%s"),
					VfsIoErr, *QuickCheckDiagnostic);
				return EHeroKillInspectStatus::IoFailure;
			}
			// SQLite 的 PRAGMA quick_check 遇到读 I/O 或锁错误时可能以普通文本行返回诊断（如 "returns error code 266"），必须先分流非损坏故障。
			const int32 ErrCodeIdx = QuickCheckDiagnostic.Find(TEXT("error code "), ESearchCase::IgnoreCase);
			if (ErrCodeIdx != INDEX_NONE)
			{
				const TCHAR* NumStart = *QuickCheckDiagnostic + ErrCodeIdx + 11;
				const int32 ExtendedCode = FCString::Atoi(NumStart);
				const int32 PrimaryCode = ExtendedCode & 0xFF;
				if (PrimaryCode == 5 || PrimaryCode == 6)
				{
					OutReason = FString::Printf(TEXT("完整性校验期间发生锁占用（SQLite 码 %d）：%s"), ExtendedCode, *QuickCheckDiagnostic);
					return EHeroKillInspectStatus::Locked;
				}
				if (PrimaryCode == 3 || PrimaryCode == 8 || PrimaryCode == 23)
				{
					OutReason = FString::Printf(TEXT("完整性校验期间发生权限拒绝（SQLite 码 %d）：%s"), ExtendedCode, *QuickCheckDiagnostic);
					return EHeroKillInspectStatus::AccessDenied;
				}
				if (PrimaryCode == 10 || PrimaryCode == 7 || PrimaryCode == 14)
				{
					OutReason = FString::Printf(TEXT("完整性校验期间发生 I/O 故障（SQLite 码 %d）：%s"), ExtendedCode, *QuickCheckDiagnostic);
					return EHeroKillInspectStatus::IoFailure;
				}
			}
			if (QuickCheckDiagnostic.Contains(TEXT("busy"), ESearchCase::IgnoreCase)
				|| QuickCheckDiagnostic.Contains(TEXT("locked"), ESearchCase::IgnoreCase))
			{
				OutReason = FString::Printf(TEXT("完整性校验期间发生锁占用：%s"), *QuickCheckDiagnostic);
				return EHeroKillInspectStatus::Locked;
			}
			if (QuickCheckDiagnostic.Contains(TEXT("permission"), ESearchCase::IgnoreCase)
				|| QuickCheckDiagnostic.Contains(TEXT("access"), ESearchCase::IgnoreCase)
				|| QuickCheckDiagnostic.Contains(TEXT("readonly"), ESearchCase::IgnoreCase))
			{
				OutReason = FString::Printf(TEXT("完整性校验期间发生权限拒绝：%s"), *QuickCheckDiagnostic);
				return EHeroKillInspectStatus::AccessDenied;
			}
			if (QuickCheckDiagnostic.Contains(TEXT("i/o error"), ESearchCase::IgnoreCase)
				|| QuickCheckDiagnostic.Contains(TEXT("ioerr"), ESearchCase::IgnoreCase)
				|| QuickCheckDiagnostic.Contains(TEXT("out of memory"), ESearchCase::IgnoreCase)
				|| QuickCheckDiagnostic.Contains(TEXT("unable to open"), ESearchCase::IgnoreCase)
				|| QuickCheckDiagnostic.Contains(TEXT("cannot open"), ESearchCase::IgnoreCase))
			{
				OutReason = FString::Printf(TEXT("完整性校验期间发生 I/O 故障：%s"), *QuickCheckDiagnostic);
				return EHeroKillInspectStatus::IoFailure;
			}
			OutReason = FString::Printf(
				TEXT("数据库完整性校验未通过（quick_check 返回损坏诊断）：%s"),
				QuickCheckDiagnostic.IsEmpty() ? TEXT("空结果") : *QuickCheckDiagnostic);
			return EHeroKillInspectStatus::ConfirmedCorrupt;
		}

		FString VerErr;
		if (!QuerySchemaVersionInConnection(Scoped.Db, OutFoundSchemaVersion, VerErr))
		{
			if (GetThreadReadVfsIoError() != 0)
			{
				OutReason = FString::Printf(TEXT("读取版本元数据期间发生 I/O 故障：%s"), *VerErr);
				return EHeroKillInspectStatus::IoFailure;
			}
			const FString LastErr = Scoped.Db.GetLastError();
			OutReason = VerErr;
			return ClassifySqliteInspectError(LastErr.IsEmpty() ? VerErr : LastErr);
		}

		TSet<FString> ExistingTables;
		{
			FSQLitePreparedStatement TablesStmt = Scoped.Db.PrepareStatement(
				TEXT("SELECT name FROM sqlite_master WHERE type = 'table';"));
			if (!TablesStmt.IsValid())
			{
				if (GetThreadReadVfsIoError() != 0)
				{
					OutReason = FString::Printf(TEXT("准备表目录查询期间发生 I/O 故障：%s"), *Scoped.Db.GetLastError());
					return EHeroKillInspectStatus::IoFailure;
				}
				const FString LastErr = Scoped.Db.GetLastError();
				OutReason = FString::Printf(TEXT("准备 sqlite_master 表目录查询失败：%s"), *LastErr);
				return ClassifySqliteInspectError(LastErr);
			}
			const int64 QueryRes = TablesStmt.Execute(
				[&ExistingTables](const FSQLitePreparedStatement& Stmt)
				{
					FString TableName;
					if (Stmt.GetColumnValueByIndex(0, TableName))
					{
						ExistingTables.Add(TableName);
					}
					return ESQLitePreparedStatementExecuteRowResult::Continue;
				});
			if (QueryRes == INDEX_NONE)
			{
				if (GetThreadReadVfsIoError() != 0)
				{
					OutReason = FString::Printf(TEXT("读取表目录期间发生 I/O 故障：%s"), *Scoped.Db.GetLastError());
					return EHeroKillInspectStatus::IoFailure;
				}
				const FString LastErr = Scoped.Db.GetLastError();
				OutReason = FString::Printf(TEXT("读取 sqlite_master 表目录失败：%s"), *LastErr);
				return ClassifySqliteInspectError(LastErr);
			}
		}

		const int32 TableCheckVersion = (OutFoundSchemaVersion > CurrentSchemaVersion)
			? CurrentSchemaVersion
			: OutFoundSchemaVersion;
		OutHasAllV1Tables = true;
		for (const FString& Expected : GetExpectedTablesForVersion(TableCheckVersion))
		{
			if (!ExistingTables.Contains(Expected))
			{
				OutHasAllV1Tables = false;
				break;
			}
		}

		if (OutFoundSchemaVersion > CurrentSchemaVersion)
		{
			return EHeroKillInspectStatus::HigherVersion;
		}
		if (!ExistingTables.Contains(TEXT("SchemaVersions")) || !OutHasAllV1Tables)
		{
			OutReason = FString::Printf(
				TEXT("数据库缺少版本 v%d 必要的表结构或版本元数据，视为损坏或不完整库"),
				FMath::Max(1, OutFoundSchemaVersion));
			return EHeroKillInspectStatus::ConfirmedCorrupt;
		}
		return OutFoundSchemaVersion < CurrentSchemaVersion
			? EHeroKillInspectStatus::NeedsUpgrade
			: EHeroKillInspectStatus::Valid;
	}

	bool CreateVerifiedConsistencyBackup(
		FSQLiteDatabase& Db,
		const FHeroKillStoragePaths& Paths,
		const FString& BackupTargetPath,
		FString& OutError,
		bool bAllowExpectedOlderVersion,
		int32 ExpectedOlderVersion)
	{
		if (!Db.IsValid())
		{
			OutError = TEXT("数据库未打开，无法创建备份");
			return false;
		}
		IFileManager::Get().MakeDirectory(*Paths.BackupsDir, true);

		const FString TempBackupPath = FPaths::Combine(
			Paths.BackupsDir,
			FString::Printf(TEXT("tmp_backup_%s.db"), *MakeFileTimestamp()));
		if (IFileManager::Get().FileExists(*TempBackupPath))
		{
			IFileManager::Get().Delete(*TempBackupPath, false, true);
		}

		FSQLitePreparedStatement VacuumStmt = Db.PrepareStatement(TEXT("VACUUM INTO $path;"));
		if (!VacuumStmt.IsValid() || !VacuumStmt.SetBindingValueByName(TEXT("$path"), TempBackupPath))
		{
			OutError = FString::Printf(TEXT("准备一致性备份语句失败（%s）：%s"), *TempBackupPath, *Db.GetLastError());
			return false;
		}
		int32 Attempts = 0;
		bool bBusy = false;
		if (!StepStatementWithRetry(VacuumStmt, 2, 10, Attempts, bBusy, OutError, Db))
		{
			IFileManager::Get().Delete(*TempBackupPath, false, true);
			return false;
		}

		int32 BackupVersion = 0;
		bool bHasTables = false;
		FString InspectReason;
		const EHeroKillInspectStatus InspectStatus = InspectDatabaseFile(TempBackupPath, BackupVersion, bHasTables, InspectReason);
		const bool bCurrentVersionValid = (InspectStatus == EHeroKillInspectStatus::Valid)
			&& (BackupVersion <= CurrentSchemaVersion)
			&& bHasTables;
		const bool bExpectedOlderValid = bAllowExpectedOlderVersion
			&& (InspectStatus == EHeroKillInspectStatus::NeedsUpgrade)
			&& (BackupVersion == ExpectedOlderVersion)
			&& (BackupVersion < CurrentSchemaVersion)
			&& bHasTables;
		if (!bCurrentVersionValid && !bExpectedOlderValid)
		{
			IFileManager::Get().Delete(*TempBackupPath, false, true);
			OutError = FString::Printf(TEXT("备份完整性校验未通过：%s"), *InspectReason);
			return false;
		}

		if (IFileManager::Get().IsReadOnly(*BackupTargetPath))
		{
			IFileManager::Get().Delete(*TempBackupPath, false, true);
			OutError = FString::Printf(TEXT("备份目标文件为只读，已保留上一份有效副本：%s"), *BackupTargetPath);
			return false;
		}

		if (IFileManager::Get().FileExists(*BackupTargetPath))
		{
			// 纵深保护：替换目标备份前先检查其是否已被新版程序升级为高版本，严禁低版本客户端覆盖高版本备份。
			int32 ExistingTargetVersion = 0;
			bool bExistingTargetTables = false;
			FString ExistingTargetReason;
			const EHeroKillInspectStatus ExistingTargetStatus = InspectDatabaseFile(
				BackupTargetPath, ExistingTargetVersion, bExistingTargetTables, ExistingTargetReason);
			if (ExistingTargetStatus == EHeroKillInspectStatus::HigherVersion || ExistingTargetVersion > CurrentSchemaVersion)
			{
				IFileManager::Get().Delete(*TempBackupPath, false, true);
				OutError = FString::Printf(
					TEXT("拒绝覆盖高版本备份目标（文件版本 v%d > 支持 v%d）：%s"),
					ExistingTargetVersion, CurrentSchemaVersion, *BackupTargetPath);
				AppendStorageLog(Paths, TEXT("ERROR"), OutError);
				return false;
			}

			// 只有已确认损坏的目标才可按原逻辑替换；暂不可读无法证明目标版本安全。
			if (ExistingTargetStatus == EHeroKillInspectStatus::Locked
				|| ExistingTargetStatus == EHeroKillInspectStatus::AccessDenied
				|| ExistingTargetStatus == EHeroKillInspectStatus::IoFailure)
			{
				IFileManager::Get().Delete(*TempBackupPath, false, true);
				OutError = FString::Printf(TEXT("备份目标体检失败，已停止发布并保留原备份：%s；%s"),
					*BackupTargetPath, *ExistingTargetReason);
				AppendStorageLog(Paths, TEXT("WARN"), OutError);
				return false;
			}

			const FString PreviousBackupHold = BackupTargetPath + TEXT(".prev");
#if PLATFORM_WINDOWS
			if (!::ReplaceFileW(
				*BackupTargetPath,
				*TempBackupPath,
				*PreviousBackupHold,
				REPLACEFILE_WRITE_THROUGH,
				nullptr,
				nullptr))
			{
				const uint32 WinErr = ::GetLastError();
				IFileManager::Get().Delete(*TempBackupPath, false, true);
				// Windows ERROR_UNABLE_TO_MOVE_REPLACEMENT_2 (1177) 等部分替换失败后，旧副本可能已落入 .prev。
				if (!IFileManager::Get().FileExists(*BackupTargetPath) && IFileManager::Get().FileExists(*PreviousBackupHold))
				{
					if (IFileManager::Get().Move(*BackupTargetPath, *PreviousBackupHold, false, true))
					{
						AppendStorageLog(Paths, TEXT("WARN"), FString::Printf(
							TEXT("ReplaceFileW 部分失败（OS 错误码 %u），已将旧副本从 %s 还原至 %s"),
							WinErr, *PreviousBackupHold, *BackupTargetPath));
					}
					else
					{
						AppendStorageLog(Paths, TEXT("WARN"), FString::Printf(
							TEXT("ReplaceFileW 部分失败（OS 错误码 %u），未能立即还原 .prev，已保留 %s 供恢复候选扫描"),
							WinErr, *PreviousBackupHold));
					}
				}
				OutError = FString::Printf(
					TEXT("原子替换一致性备份失败（OS 错误码 %u），已保留上一份有效副本：%s"),
					WinErr, *BackupTargetPath);
				return false;
			}
			IFileManager::Get().Delete(*PreviousBackupHold, false, true);
			return true;
#else
			if (!IFileManager::Get().Move(*PreviousBackupHold, *BackupTargetPath, true, true))
			{
				IFileManager::Get().Delete(*TempBackupPath, false, true);
				OutError = FString::Printf(TEXT("备份旧副本失败，已保留原备份：%s"), *BackupTargetPath);
				return false;
			}
			if (!IFileManager::Get().Move(*BackupTargetPath, *TempBackupPath, true, true))
			{
				IFileManager::Get().Move(*BackupTargetPath, *PreviousBackupHold, true, true);
				IFileManager::Get().Delete(*TempBackupPath, false, true);
				OutError = FString::Printf(TEXT("替换备份失败并已还原上一份有效副本：%s"), *BackupTargetPath);
				return false;
			}
			IFileManager::Get().Delete(*PreviousBackupHold, false, true);
			return true;
#endif
		}

		// 若检查后出现新的目标文件，拒绝覆盖未经体检的备份。
		if (!IFileManager::Get().Move(*BackupTargetPath, *TempBackupPath, false, true))
		{
			IFileManager::Get().Delete(*TempBackupPath, false, true);
			OutError = FString::Printf(TEXT("写入新一致性备份文件失败：%s"), *BackupTargetPath);
			return false;
		}
		return true;
	}

	bool WritePendingRecoveryMarker(const FHeroKillStoragePaths& Paths, const FString& PreservedCorruptPath, FString& OutError)
	{
		if (Paths.RecoveryMarkerPath.IsEmpty())
		{
			OutError = TEXT("待恢复状态标记路径为空");
			return false;
		}
		if (IFileManager::Get().DirectoryExists(*Paths.RecoveryMarkerPath))
		{
			OutError = FString::Printf(TEXT("待恢复标记路径被同名目录占用，无法写入：%s"), *Paths.RecoveryMarkerPath);
			return false;
		}
		IFileManager::Get().MakeDirectory(*Paths.LogsDir, true);
		const FString Content = FString::Printf(TEXT("%s\n"), *PreservedCorruptPath);
		if (!FFileHelper::SaveStringToFile(Content, *Paths.RecoveryMarkerPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
			|| !IFileManager::Get().FileExists(*Paths.RecoveryMarkerPath))
		{
			OutError = FString::Printf(TEXT("写入待恢复标记文件失败：%s"), *Paths.RecoveryMarkerPath);
			return false;
		}
		return true;
	}

	bool ReadPendingRecoveryMarker(const FHeroKillStoragePaths& Paths, FString& OutPreservedCorruptPath)
	{
		OutPreservedCorruptPath.Reset();
		if (Paths.RecoveryMarkerPath.IsEmpty() || !IFileManager::Get().FileExists(*Paths.RecoveryMarkerPath))
		{
			return false;
		}
		FString Content;
		if (FFileHelper::LoadFileToString(Content, *Paths.RecoveryMarkerPath))
		{
			Content.TrimStartAndEndInline();
			OutPreservedCorruptPath = Content;
		}
		return true;
	}

	bool ClearPendingRecoveryMarker(const FHeroKillStoragePaths& Paths, FString* OutError)
	{
		if (Paths.RecoveryMarkerPath.IsEmpty())
		{
			return true;
		}
		if (IFileManager::Get().DirectoryExists(*Paths.RecoveryMarkerPath))
		{
			if (OutError != nullptr)
			{
				*OutError = FString::Printf(TEXT("待恢复标记路径被同名目录占用，无法清理：%s"), *Paths.RecoveryMarkerPath);
			}
			return false;
		}
		if (!IFileManager::Get().FileExists(*Paths.RecoveryMarkerPath))
		{
			return true;
		}
		if (!IFileManager::Get().Delete(*Paths.RecoveryMarkerPath, false, true))
		{
			if (OutError != nullptr)
			{
				*OutError = FString::Printf(TEXT("清理待恢复标记文件失败：%s"), *Paths.RecoveryMarkerPath);
			}
			return false;
		}
		return true;
	}

	bool TryRecoverFromExistingBackups(
		const FHeroKillStoragePaths& Paths,
		const FString& PreservedCorruptPath,
		FHeroKillStorageResult& InOutResult)
	{
		InOutResult.PreservedCorruptPath = PreservedCorruptPath;

		TArray<FString> CandidateBackups;
		if (IFileManager::Get().FileExists(*Paths.LatestBackupPath))
		{
			CandidateBackups.Add(Paths.LatestBackupPath);
		}
		const FString LatestBackupPrevPath = Paths.LatestBackupPath + TEXT(".prev");
		if (IFileManager::Get().FileExists(*LatestBackupPrevPath))
		{
			CandidateBackups.Add(LatestBackupPrevPath);
		}
		TArray<FString> FoundFiles;
		IFileManager::Get().FindFiles(FoundFiles, *FPaths::Combine(Paths.BackupsDir, TEXT("*.db")), true, false);
		FoundFiles.Sort([](const FString& A, const FString& B) { return A > B; });
		for (const FString& Name : FoundFiles)
		{
			const FString FullPath = FPaths::Combine(Paths.BackupsDir, Name);
			if (!CandidateBackups.Contains(FullPath))
			{
				CandidateBackups.Add(FullPath);
			}
		}
		TArray<FString> FoundPrevFiles;
		IFileManager::Get().FindFiles(FoundPrevFiles, *FPaths::Combine(Paths.BackupsDir, TEXT("*.db.prev")), true, false);
		FoundPrevFiles.Sort([](const FString& A, const FString& B) { return A > B; });
		for (const FString& Name : FoundPrevFiles)
		{
			const FString FullPath = FPaths::Combine(Paths.BackupsDir, Name);
			if (!CandidateBackups.Contains(FullPath))
			{
				CandidateBackups.Add(FullPath);
			}
		}

		// 判定备份是否具备恢复资格：接受当前版本 Valid，或十表齐全的预期低版本（NeedsUpgrade）迁移前快照；严禁恢复高版本库。
		auto IsRecoverableStatus = [](EHeroKillInspectStatus Status, int32 Version, bool bHasAllTables) -> bool
		{
			if (Version > CurrentSchemaVersion || !bHasAllTables)
			{
				return false;
			}
			return Status == EHeroKillInspectStatus::Valid
				|| (Status == EHeroKillInspectStatus::NeedsUpgrade && Version >= 0 && Version < CurrentSchemaVersion);
		};

		// 尝试将单个已通过体检的候选备份复制到临时路径、复核完整性与版本后替换活动主库。
		auto TryApplyCandidate = [&](const FString& BackupPath, EHeroKillInspectStatus ExpectedStatus, int32 ExpectedVersion) -> bool
		{
			const FString TempRestorePath = Paths.DatabasePath + TEXT(".restoring");
			// 已通过体检的备份复制失败也可能是临时占用或 I/O 故障，不能因此回退旧快照。
			if (IFileManager::Get().Copy(*TempRestorePath, *BackupPath, true, true) != COPY_OK)
			{
				IFileManager::Get().Delete(*TempRestorePath, false, true);
				InOutResult.ErrorCode = EHeroKillStorageErrorCode::IoFailure;
				InOutResult.TargetPath = BackupPath;
				InOutResult.Message = FString::Printf(TEXT("复制已验证备份失败，已停止恢复：%s"), *BackupPath);
				AppendStorageLog(Paths, TEXT("ERROR"), InOutResult.Message);
				return false;
			}

			int32 RestoredVersion = 0;
			bool bRestoredTables = false;
			FString VerifyReason;
			const EHeroKillInspectStatus RestoredStatus = InspectDatabaseFile(
				TempRestorePath, RestoredVersion, bRestoredTables, VerifyReason);
			if (!IsRecoverableStatus(RestoredStatus, RestoredVersion, bRestoredTables)
				|| RestoredStatus != ExpectedStatus
				|| RestoredVersion != ExpectedVersion)
			{
				IFileManager::Get().Delete(*TempRestorePath, false, true);
				InOutResult.ErrorCode = EHeroKillStorageErrorCode::IoFailure;
				InOutResult.TargetPath = BackupPath;
				InOutResult.Message = FString::Printf(TEXT("恢复临时副本校验未通过，已停止恢复：%s；%s"), *BackupPath, *VerifyReason);
				AppendStorageLog(Paths, TEXT("ERROR"), InOutResult.Message);
				return false;
			}

			if (!IFileManager::Get().Move(*Paths.DatabasePath, *TempRestorePath, true, true))
			{
				IFileManager::Get().Delete(*TempRestorePath, false, true);
				InOutResult.ErrorCode = EHeroKillStorageErrorCode::PathNotWritable;
				InOutResult.TargetPath = Paths.DatabasePath;
				InOutResult.Message = FString::Printf(TEXT("无法写回已验证的恢复副本，已停止恢复：%s"), *Paths.DatabasePath);
				AppendStorageLog(Paths, TEXT("ERROR"), InOutResult.Message);
				return false;
			}

			ClearPendingRecoveryMarker(Paths);
			InOutResult.bRecoveredFromBackup = true;
			InOutResult.BackupUsedPath = BackupPath;
			InOutResult.FoundSchemaVersion = RestoredVersion;
			AppendStorageLog(
				Paths,
				TEXT("WARN"),
				FString::Printf(TEXT("检测到主库损坏，已保留损坏现场 %s 并从有效备份 %s（v%d）恢复"),
					*PreservedCorruptPath, *BackupPath, RestoredVersion));
			return true;
		};

		// 先完整扫描全部候选备份：一旦发现最新备份或任一候选为高版本（HigherVersion），立即中止恢复并保留待恢复标记，
		// 严禁跳过高版本备份去应用旧版本快照（防止静默回退数据及后续自动刷新覆盖高版本备份）。
		TArray<TPair<FString, int32>> ValidCandidates;
		TArray<TPair<FString, int32>> UpgradeCandidates;
		for (const FString& BackupPath : CandidateBackups)
		{
			int32 BackupVersion = 0;
			bool bHasTables = false;
			FString VerifyReason;
			const EHeroKillInspectStatus BackupStatus = InspectDatabaseFile(BackupPath, BackupVersion, bHasTables, VerifyReason);
			if (BackupStatus == EHeroKillInspectStatus::HigherVersion || BackupVersion > CurrentSchemaVersion)
			{
				FString MarkerErr;
				WritePendingRecoveryMarker(Paths, PreservedCorruptPath, MarkerErr);
				InOutResult.ErrorCode = EHeroKillStorageErrorCode::IncompatibleHigherVersion;
				InOutResult.FoundSchemaVersion = BackupVersion;
				InOutResult.TargetPath = BackupPath;
				InOutResult.Message = FString::Printf(
					TEXT("检测到高于当前程序版本的备份文件（v%d > 支持 v%d，路径：%s），已阻止回退至旧快照并保护高版本备份不被覆盖，请使用新版程序恢复。"),
					BackupVersion, CurrentSchemaVersion, *BackupPath);
				AppendStorageLog(Paths, TEXT("ERROR"), InOutResult.Message);
				return false;
			}
			// 候选备份的读故障不能作为跳过该快照的依据；待恢复标记已在移走坏库前落盘。
			if (BackupStatus == EHeroKillInspectStatus::Locked
				|| BackupStatus == EHeroKillInspectStatus::AccessDenied
				|| BackupStatus == EHeroKillInspectStatus::IoFailure)
			{
				InOutResult.ErrorCode = BackupStatus == EHeroKillInspectStatus::Locked
					? EHeroKillStorageErrorCode::LockConflict
					: (BackupStatus == EHeroKillInspectStatus::AccessDenied
						? EHeroKillStorageErrorCode::PathNotWritable : EHeroKillStorageErrorCode::IoFailure);
				InOutResult.TargetPath = BackupPath;
				InOutResult.Message = FString::Printf(TEXT("备份暂不可读，已停止恢复并保留待恢复状态：%s；%s"),
					*BackupPath, *VerifyReason);
				AppendStorageLog(Paths, TEXT("ERROR"), InOutResult.Message);
				return false;
			}
			if (!IsRecoverableStatus(BackupStatus, BackupVersion, bHasTables))
			{
				AppendStorageLog(Paths, TEXT("WARN"), FString::Printf(TEXT("跳过无效备份 %s：%s"), *BackupPath, *VerifyReason));
				continue;
			}
			if (BackupStatus == EHeroKillInspectStatus::Valid)
			{
				ValidCandidates.Emplace(BackupPath, BackupVersion);
			}
			else
			{
				UpgradeCandidates.Emplace(BackupPath, BackupVersion);
			}
		}

		// 优先恢复第一个已验证的当前版本备份；不存在此类备份时才选择已验证的迁移前快照。
		// 选定副本后的复制、复核或写入故障均保留待恢复状态，避免原本可用的最新数据被静默回退。
		if (!ValidCandidates.IsEmpty())
		{
			const TPair<FString, int32>& Candidate = ValidCandidates[0];
			return TryApplyCandidate(Candidate.Key, EHeroKillInspectStatus::Valid, Candidate.Value);
		}
		if (!UpgradeCandidates.IsEmpty())
		{
			const TPair<FString, int32>& Candidate = UpgradeCandidates[0];
			return TryApplyCandidate(Candidate.Key, EHeroKillInspectStatus::NeedsUpgrade, Candidate.Value);
		}

		FString MarkerErr;
		WritePendingRecoveryMarker(Paths, PreservedCorruptPath, MarkerErr);
		InOutResult.ErrorCode = EHeroKillStorageErrorCode::DatabaseCorruptNoBackup;
		InOutResult.TargetPath = Paths.DatabasePath;
		InOutResult.Message = FString::Printf(
			TEXT("主数据库已损坏且无有效备份可恢复（已保留损坏原文件至 %s），请先备份日志后另建新档案。"),
			*PreservedCorruptPath);
		AppendStorageLog(Paths, TEXT("ERROR"), InOutResult.Message);
		return false;
	}

	bool PreserveCorruptAndRecover(
		const FHeroKillStoragePaths& Paths,
		FHeroKillStorageResult& InOutResult)
	{
		const FString Timestamp = MakeFileTimestamp();
		const FString PreservedPath = FPaths::Combine(
			Paths.LogsDir,
			FString::Printf(TEXT("player.corrupt_%s.db"), *Timestamp));

		IFileManager::Get().MakeDirectory(*Paths.LogsDir, true);

		// 必须在移走活动坏库前先可靠落盘待恢复标记；若标记写入失败，保留原坏库在活动路径以阻断下次普通启动静默建空库。
		FString MarkerErr;
		if (!WritePendingRecoveryMarker(Paths, PreservedPath, MarkerErr))
		{
			InOutResult.ErrorCode = EHeroKillStorageErrorCode::PathNotWritable;
			InOutResult.TargetPath = Paths.RecoveryMarkerPath;
			InOutResult.Message = FString::Printf(
				TEXT("主库已损坏但待恢复状态标记落盘失败（已保留原坏库在活动路径，防止后续静默建空库）：%s"),
				*MarkerErr);
			AppendStorageLog(Paths, TEXT("ERROR"), InOutResult.Message);
			return false;
		}

		if (!IFileManager::Get().Move(*PreservedPath, *Paths.DatabasePath, true, true))
		{
			ClearPendingRecoveryMarker(Paths);
			InOutResult.ErrorCode = EHeroKillStorageErrorCode::PathNotWritable;
			InOutResult.TargetPath = Paths.DatabasePath;
			InOutResult.Message = FString::Printf(TEXT("主库损坏且无法移走保留损坏现场：%s"), *Paths.DatabasePath);
			return false;
		}

		for (const TCHAR* Suffix : {TEXT("-journal"), TEXT("-wal"), TEXT("-shm")})
		{
			const FString Sidecar = Paths.DatabasePath + Suffix;
			if (IFileManager::Get().FileExists(*Sidecar))
			{
				IFileManager::Get().Delete(*Sidecar, false, true);
			}
		}

		return TryRecoverFromExistingBackups(Paths, PreservedPath, InOutResult);
	}
}
