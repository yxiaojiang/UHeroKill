// 版权与工程归属：HeroKill
// 职责：注册兼容真实只读访问的 SQLite VFS 包装层，避免 UE 5.4.3 默认 HAL VFS 在只读模式下索取写句柄；并提供测试用读 I/O 故障注入守卫。
// 依赖：HeroKillStorageInternal.h、HeroKillStorageTypes.h、IncludeSQLite.h 与 UE HAL。
// 生命周期边界：VFS 在进程内懒注册一次并仅拦截 SQLITE_OPEN_READONLY 打开路径，其余路径原样透传给引擎默认 VFS。

#include "Storage/HeroKillStorageInternal.h"

#include "HAL/CriticalSection.h"
#include "HAL/PlatformFile.h"
#include "HAL/PlatformFileManager.h"
#include "IncludeSQLite.h"
#include "Misc/ScopeLock.h"
#include "Templates/Atomic.h"

namespace
{
	/** 只读读取 I/O 故障注入倒计时：-1 表示关闭，0 表示立即返回 SQLITE_IOERR_READ，正数表示放行一次并递减。 */
	TAtomic<int32> GReadIoFaultCountdown(-1);

	/** 当前线程只读 VFS 最近一次发生的底层 I/O 错误码（0 表示无 I/O 错误）。 */
	thread_local int32 GThreadLastReadVfsIoError = SQLITE_OK;

	bool ShouldInjectReadIoFault()
	{
		while (true)
		{
			const int32 Current = GReadIoFaultCountdown.Load();
			if (Current < 0)
			{
				return false;
			}
			if (Current == 0)
			{
				return true;
			}
			int32 Expected = Current;
			if (GReadIoFaultCountdown.CompareExchange(Expected, Current - 1))
			{
				return false;
			}
		}
	}

	/** 仅用于 SQLITE_OPEN_READONLY 连接的轻量 SQLite 文件句柄包装。 */
	struct FHeroKillRoSqliteFile
	{
		sqlite3_file Base;
		IFileHandle* FileHandle;
		int32 LockMode;
	};

	int RoClose(sqlite3_file* InFile)
	{
		FHeroKillRoSqliteFile* File = reinterpret_cast<FHeroKillRoSqliteFile*>(InFile);
		if (File != nullptr && File->FileHandle != nullptr)
		{
			delete File->FileHandle;
			File->FileHandle = nullptr;
		}
		return SQLITE_OK;
	}

	int RoRead(sqlite3_file* InFile, void* OutBuffer, int InAmountBytes, sqlite3_int64 InOffsetBytes)
	{
		if (ShouldInjectReadIoFault())
		{
			GThreadLastReadVfsIoError = SQLITE_IOERR_READ;
			return SQLITE_IOERR_READ;
		}

		FHeroKillRoSqliteFile* File = reinterpret_cast<FHeroKillRoSqliteFile*>(InFile);
		if (File == nullptr || File->FileHandle == nullptr)
		{
			GThreadLastReadVfsIoError = SQLITE_IOERR_READ;
			return SQLITE_IOERR_READ;
		}

		FMemory::Memzero(OutBuffer, InAmountBytes);
		if (!File->FileHandle->Seek(InOffsetBytes))
		{
			GThreadLastReadVfsIoError = SQLITE_IOERR_SEEK;
			return SQLITE_IOERR_SEEK;
		}
		if (!File->FileHandle->Read(static_cast<uint8*>(OutBuffer), InAmountBytes))
		{
			const int64 CurrentPos = File->FileHandle->Tell();
			const int64 FileSize = File->FileHandle->Size();
			if (FileSize >= 0 && CurrentPos >= FileSize)
			{
				return SQLITE_IOERR_SHORT_READ;
			}
			GThreadLastReadVfsIoError = SQLITE_IOERR_READ;
			return SQLITE_IOERR_READ;
		}
		return SQLITE_OK;
	}

	int RoWrite(sqlite3_file*, const void*, int, sqlite3_int64)
	{
		return SQLITE_READONLY;
	}

	int RoTruncate(sqlite3_file*, sqlite3_int64)
	{
		return SQLITE_READONLY;
	}

	int RoSync(sqlite3_file*, int)
	{
		return SQLITE_OK;
	}

	int RoFileSize(sqlite3_file* InFile, sqlite3_int64* OutSizePtr)
	{
		FHeroKillRoSqliteFile* File = reinterpret_cast<FHeroKillRoSqliteFile*>(InFile);
		if (File == nullptr || File->FileHandle == nullptr || OutSizePtr == nullptr)
		{
			GThreadLastReadVfsIoError = SQLITE_IOERR_FSTAT;
			return SQLITE_IOERR_FSTAT;
		}
		const int64 Sz = File->FileHandle->Size();
		if (Sz < 0)
		{
			GThreadLastReadVfsIoError = SQLITE_IOERR_FSTAT;
			return SQLITE_IOERR_FSTAT;
		}
		*OutSizePtr = Sz;
		return SQLITE_OK;
	}

	int RoLock(sqlite3_file* InFile, int InLockMode)
	{
		FHeroKillRoSqliteFile* File = reinterpret_cast<FHeroKillRoSqliteFile*>(InFile);
		if (File != nullptr)
		{
			File->LockMode = InLockMode;
		}
		return SQLITE_OK;
	}

	int RoUnlock(sqlite3_file* InFile, int InLockMode)
	{
		FHeroKillRoSqliteFile* File = reinterpret_cast<FHeroKillRoSqliteFile*>(InFile);
		if (File != nullptr)
		{
			File->LockMode = InLockMode;
		}
		return SQLITE_OK;
	}

	int RoCheckReservedLock(sqlite3_file*, int* OutIsLocked)
	{
		if (OutIsLocked != nullptr)
		{
			*OutIsLocked = 0;
		}
		return SQLITE_OK;
	}

	int RoFileControl(sqlite3_file* InFile, int InOp, void* InOutOpData)
	{
		FHeroKillRoSqliteFile* File = reinterpret_cast<FHeroKillRoSqliteFile*>(InFile);
		if (InOp == SQLITE_FCNTL_LOCKSTATE && File != nullptr && InOutOpData != nullptr)
		{
			*static_cast<int*>(InOutOpData) = File->LockMode;
			return SQLITE_OK;
		}
		return SQLITE_NOTFOUND;
	}

	int RoSectorSize(sqlite3_file*)
	{
		return 4096;
	}

	int RoDeviceCharacteristics(sqlite3_file*)
	{
		return SQLITE_IOCAP_UNDELETABLE_WHEN_OPEN;
	}

	const sqlite3_io_methods GRoIoMethods = {
		1,
		&RoClose,
		&RoRead,
		&RoWrite,
		&RoTruncate,
		&RoSync,
		&RoFileSize,
		&RoLock,
		&RoUnlock,
		&RoCheckReservedLock,
		&RoFileControl,
		&RoSectorSize,
		&RoDeviceCharacteristics
	};

	sqlite3_vfs* GParentVfs = nullptr;
	sqlite3_vfs GWrapperVfs = {};
	bool GWrapperVfsRegistered = false;

	int VfsOpen(sqlite3_vfs*, const char* InName, sqlite3_file* OutFile, int InFlags, int* OutFlags)
	{
		// 仅对显式只读打开路径改用纯只读句柄（不申请写权限，且禁止与已有写句柄共享以保持锁互斥）。
		if ((InFlags & SQLITE_OPEN_READONLY) != 0 && InName != nullptr && InName[0] != '\0')
		{
			const FString Filename = UTF8_TO_TCHAR(InName);
			IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
			IFileHandle* Handle = PlatformFile.OpenRead(*Filename, /*bAllowWrite=*/false);
			if (Handle == nullptr)
			{
				return SQLITE_CANTOPEN;
			}
			FHeroKillRoSqliteFile* RoFile = reinterpret_cast<FHeroKillRoSqliteFile*>(OutFile);
			FMemory::Memzero(RoFile, sizeof(FHeroKillRoSqliteFile));
			RoFile->Base.pMethods = &GRoIoMethods;
			RoFile->FileHandle = Handle;
			RoFile->LockMode = SQLITE_LOCK_NONE;
			if (OutFlags != nullptr)
			{
				*OutFlags = SQLITE_OPEN_READONLY;
			}
			return SQLITE_OK;
		}
		return GParentVfs->xOpen(GParentVfs, InName, OutFile, InFlags, OutFlags);
	}

	int VfsDelete(sqlite3_vfs*, const char* InName, int InSyncDir)
	{
		return GParentVfs->xDelete(GParentVfs, InName, InSyncDir);
	}

	int VfsAccess(sqlite3_vfs*, const char* InName, int InFlags, int* OutRes)
	{
		return GParentVfs->xAccess(GParentVfs, InName, InFlags, OutRes);
	}

	int VfsFullPathname(sqlite3_vfs*, const char* InName, int InOutBytes, char* OutBuf)
	{
		return GParentVfs->xFullPathname(GParentVfs, InName, InOutBytes, OutBuf);
	}

	void* VfsDlOpen(sqlite3_vfs*, const char* InFilename)
	{
		return GParentVfs->xDlOpen ? GParentVfs->xDlOpen(GParentVfs, InFilename) : nullptr;
	}

	void VfsDlError(sqlite3_vfs*, int InBytes, char* OutMsg)
	{
		if (GParentVfs->xDlError)
		{
			GParentVfs->xDlError(GParentVfs, InBytes, OutMsg);
		}
	}

	void (*VfsDlSym(sqlite3_vfs*, void* InHandle, const char* InSymbol))(void)
	{
		return GParentVfs->xDlSym ? GParentVfs->xDlSym(GParentVfs, InHandle, InSymbol) : nullptr;
	}

	void VfsDlClose(sqlite3_vfs*, void* InHandle)
	{
		if (GParentVfs->xDlClose)
		{
			GParentVfs->xDlClose(GParentVfs, InHandle);
		}
	}

	int VfsRandomness(sqlite3_vfs*, int InBytes, char* OutBuf)
	{
		return GParentVfs->xRandomness(GParentVfs, InBytes, OutBuf);
	}

	int VfsSleep(sqlite3_vfs*, int InMicroseconds)
	{
		return GParentVfs->xSleep(GParentVfs, InMicroseconds);
	}

	int VfsCurrentTime(sqlite3_vfs*, double* OutTime)
	{
		return GParentVfs->xCurrentTime(GParentVfs, OutTime);
	}

	int VfsGetLastError(sqlite3_vfs*, int InBytes, char* OutBuf)
	{
		return GParentVfs->xGetLastError(GParentVfs, InBytes, OutBuf);
	}

	int VfsCurrentTimeInt64(sqlite3_vfs*, sqlite3_int64* OutTime)
	{
		return GParentVfs->xCurrentTimeInt64 ? GParentVfs->xCurrentTimeInt64(GParentVfs, OutTime) : SQLITE_OK;
	}
}

FHeroKillScopedStorageReadIoFault::FHeroKillScopedStorageReadIoFault(int32 SucceedReadCountBeforeFail)
{
	PreviousCountdown = GReadIoFaultCountdown.Exchange(FMath::Max(0, SucceedReadCountBeforeFail));
}

FHeroKillScopedStorageReadIoFault::~FHeroKillScopedStorageReadIoFault()
{
	GReadIoFaultCountdown.Store(PreviousCountdown);
}

namespace HeroKillStorageInternal
{
	void ResetThreadReadVfsIoError()
	{
		GThreadLastReadVfsIoError = SQLITE_OK;
	}

	int32 GetThreadReadVfsIoError()
	{
		return GThreadLastReadVfsIoError;
	}

	void EnsureReadOnlyCompatibleVfsRegistered()
	{
		static FCriticalSection RegistrationMutex;
		FScopeLock Lock(&RegistrationMutex);
		if (GWrapperVfsRegistered)
		{
			return;
		}

		// 借用一次局部 FSQLiteDatabase 构造触发 SQLiteCore 模块完成默认 VFS 初始化。
		{
			FSQLiteDatabase InitTrigger;
		}

		sqlite3_vfs* BaseVfs = sqlite3_vfs_find(nullptr);
		if (BaseVfs == nullptr)
		{
			return;
		}

		GParentVfs = BaseVfs;
		FMemory::Memzero(&GWrapperVfs, sizeof(GWrapperVfs));
		GWrapperVfs.iVersion = BaseVfs->iVersion;
		GWrapperVfs.szOsFile = FMath::Max(BaseVfs->szOsFile, static_cast<int>(sizeof(FHeroKillRoSqliteFile)));
		GWrapperVfs.mxPathname = BaseVfs->mxPathname;
		GWrapperVfs.zName = "herokill_ro_compat";
		GWrapperVfs.pAppData = BaseVfs;
		GWrapperVfs.xOpen = &VfsOpen;
		GWrapperVfs.xDelete = &VfsDelete;
		GWrapperVfs.xAccess = &VfsAccess;
		GWrapperVfs.xFullPathname = &VfsFullPathname;
		GWrapperVfs.xDlOpen = BaseVfs->xDlOpen ? &VfsDlOpen : nullptr;
		GWrapperVfs.xDlError = BaseVfs->xDlError ? &VfsDlError : nullptr;
		GWrapperVfs.xDlSym = BaseVfs->xDlSym ? &VfsDlSym : nullptr;
		GWrapperVfs.xDlClose = BaseVfs->xDlClose ? &VfsDlClose : nullptr;
		GWrapperVfs.xRandomness = &VfsRandomness;
		GWrapperVfs.xSleep = &VfsSleep;
		GWrapperVfs.xCurrentTime = &VfsCurrentTime;
		GWrapperVfs.xGetLastError = &VfsGetLastError;
		GWrapperVfs.xCurrentTimeInt64 = BaseVfs->xCurrentTimeInt64 ? &VfsCurrentTimeInt64 : nullptr;

		if (sqlite3_vfs_register(&GWrapperVfs, /*makeDflt=*/1) == SQLITE_OK)
		{
			GWrapperVfsRegistered = true;
		}
	}
}
