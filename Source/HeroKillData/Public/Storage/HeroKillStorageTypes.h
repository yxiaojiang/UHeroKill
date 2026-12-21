// 版权与工程归属：HeroKill
// 职责：定义 HeroKillData 本地 SQLiteCore 存储、错误码、备份恢复结果与配装回读校验结构。
// 依赖：UE Core 与 HeroKillCore 印槽/诊断值模型。
// 生命周期边界：纯值类型接口契约，可在游戏模块与自动化测试之间安全传递，不持有数据库连接句柄。

#pragma once

#include "CoreMinimal.h"
#include "Seals/HeroKillSealLoadout.h"

/**
 * 本地存储操作错误码枚举。
 * 职责：为调用方与 UI 提供可编程判定的错误分类，避免依赖脆弱的字符串匹配。
 */
enum class EHeroKillStorageErrorCode : uint8
{
	None = 0,
	DirectoryCreateFailed,
	PathNotWritable,
	DatabaseOpenFailed,
	IoFailure,
	DatabaseCorruptRecovered,
	DatabaseCorruptNoBackup,
	IncompatibleHigherVersion,
	LockConflict,
	TransactionFailed,
	SqlExecutionFailed,
	InvalidInput,
	NotFound
};

/**
 * 本地存储初始化选项。
 * 职责：控制根目录路径与锁竞争退避参数，测试环境可注入隔离临时目录。
 */
struct HEROKILLDATA_API FHeroKillStorageOptions
{
	/** 存储根目录；为空时自动解析为 %LOCALAPPDATA%\HeroKill。 */
	FString StorageRootDir;

	/** 遇到文件锁或 SQLITE_BUSY 锁占用时的最大退避重试次数（不含首次尝试）。 */
	int32 LockRetryCount = 5;

	/** 首次重试等待毫秒数（后续按指数退避递增）。 */
	int32 LockRetryBaseDelayMs = 15;

	/** 成功提交写入后是否自动刷新一致性备份副本。 */
	bool bAutoBackupOnWrite = true;
};

/**
 * 本地存储目录与关键文件路径集合。
 * 职责：集中记录主库、日志目录、备份目录与一致性备份的规范化绝对路径。
 */
struct HEROKILLDATA_API FHeroKillStoragePaths
{
	FString RootDir;
	FString DatabasePath;
	FString LogsDir;
	FString BackupsDir;
	FString LatestBackupPath;
	FString LogFilePath;
	FString RecoveryMarkerPath;
};

/**
 * 存储操作统一返回结果。
 * 职责：携带成功标志、错误码、受影响路径、主库提交与备份刷新分离状态及故障恢复元数据。
 */
struct HEROKILLDATA_API FHeroKillStorageResult
{
	bool bSuccess = false;
	EHeroKillStorageErrorCode ErrorCode = EHeroKillStorageErrorCode::None;
	FString TargetPath;
	FString Message;
	/** 仅当主数据库写事务已提交落盘时为 true，用于区分主库已提交与后续备份失败。 */
	bool bPrimaryCommitted = false;
	/** 当次操作的一致性备份生成或刷新是否成功。 */
	bool bBackupSucceeded = false;
	/** 备份创建或发布失败时的具体路径与原因（主库可能已提交）。 */
	FString BackupErrorMessage;
	bool bRecoveredFromBackup = false;
	FString PreservedCorruptPath;
	FString BackupUsedPath;
	int32 FoundSchemaVersion = 0;
	int32 SupportedSchemaVersion = 2;
	int32 RetryAttemptsUsed = 0;
};

/**
 * 持久化英雄配装方案模型。
 * 职责：映射 HeroLoadouts 与 LoadoutSeals 的完整方案及全部槽位配置。
 */
struct HEROKILLDATA_API FHeroKillSavedLoadout
{
	int64 LoadoutId = 0;
	FString Name;
	FString HeroId;
	FString ContentVersion;
	TArray<FHeroKillSealSlot> Slots;
};

/**
 * 已存配装单槽失效诊断条目。
 * 职责：精确定位因静态数据删改或规则冲突导致的失效槽位，同时保留原始配装供用户修复。
 */
struct HEROKILLDATA_API FHeroKillLoadoutSlotIssue
{
	FHeroKillSealSlot Slot;
	TOptional<FHeroKillSealSlot> ConflictingSlot;
	FString IssueCode;
	FString Reason;
};

/**
 * 配装方案静态数据重校验报告。
 * 职责：汇总英雄、各印槽结构冲突与孤儿辅印绑定诊断，不修改原始配装条目。
 */
struct HEROKILLDATA_API FHeroKillLoadoutValidationReport
{
	bool bValid = false;
	bool bHeroValid = false;
	FString HeroIssueCode;
	FString HeroIssueReason;
	TArray<FHeroKillLoadoutSlotIssue> SlotIssues;
	TArray<FHeroKillSealBindingDiagnostic> BindingDiagnostics;
};

/**
 * 数据库 V1 结构与数据量检查摘要。
 * 职责：供运维、诊断与自动化测试核验 V1 全量表结构与持久化条目数。
 */
struct HEROKILLDATA_API FHeroKillStorageSnapshotInfo
{
	int32 SchemaVersion = 0;
	TArray<FString> ExistingTables;
	FString DefaultProfileId;
	int64 LoadoutCount = 0;
	int64 CustomDeckCount = 0;
	int64 BattleRecordCount = 0;
};

/**
 * 自动化测试用只读 VFS 读 I/O 故障注入守卫。
 * 职责：在作用域内令 SQLite 只读通道放行指定次数读后返回 SQLITE_IOERR_READ，验证启动体检将 I/O 故障与确认损坏隔离且不搬移主库。
 * 生命周期边界：析构自动恢复原状态，严禁在生产流程长期持有。
 */
struct HEROKILLDATA_API FHeroKillScopedStorageReadIoFault
{
	explicit FHeroKillScopedStorageReadIoFault(int32 SucceedReadCountBeforeFail = 0);
	~FHeroKillScopedStorageReadIoFault();

	FHeroKillScopedStorageReadIoFault(const FHeroKillScopedStorageReadIoFault&) = delete;
	FHeroKillScopedStorageReadIoFault& operator=(const FHeroKillScopedStorageReadIoFault&) = delete;

private:
	int32 PreviousCountdown = -1;
};
