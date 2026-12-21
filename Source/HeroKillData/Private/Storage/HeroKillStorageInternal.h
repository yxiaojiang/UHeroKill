// 版权与工程归属：HeroKill
// 职责：声明 HeroKillData 存储层内部共享常量、文件访问分流、锁重试、Schema 构建、备份恢复与共用读写连接助手。
// 依赖：UE Core、SQLiteCore（FSQLiteDatabase / FSQLitePreparedStatement）与 HeroKillStorageTypes.h。
// 生命周期边界：仅限 HeroKillData/Private/Storage 内部编译单元包含，不对外导出。

#pragma once

#include "CoreMinimal.h"
#include "SQLiteDatabase.h"
#include "Storage/HeroKillStorageService.h"
#include "Storage/HeroKillStorageTypes.h"

namespace HeroKillStorageInternal
{
	/** 当前数据库结构版本号，与 FHeroKillStorageService::SupportedSchemaVersion 保持单一真值源。 */
	constexpr int32 CurrentSchemaVersion = FHeroKillStorageService::SupportedSchemaVersion;

	/** 主槽与辅槽在统一 SlotIndex 空间中的步长偏移，保证 (LoadoutId, SlotIndex) 唯一且互不碰撞。 */
	constexpr int32 SupportSlotIndexOffset = 100000;

	/** 数据库启动体检结果分类，严禁将锁占用或权限拒绝误判为坏库。 */
	enum class EHeroKillInspectStatus : uint8
	{
		Valid = 0,
		NeedsUpgrade,
		HigherVersion,
		Locked,
		AccessDenied,
		IoFailure,
		ConfirmedCorrupt
	};

	/** 文件打开探测分类。 */
	enum class EHeroKillOpenProbeStatus : uint8
	{
		Ok = 0,
		Locked,
		AccessDenied,
		IoFailure
	};

	/** 返回 V1 必须全部存在的 10 张数据表名称列表。 */
	const TArray<FString>& GetExpectedV1Tables();

	/** 返回 V2 必须全部存在的数据表名称列表（含 V1 十表及 V2 养成战绩扩展表）。 */
	const TArray<FString>& GetExpectedV2Tables();

	/** 按数据库版本返回对应必须存在的表名清单（分版本体检恢复）。 */
	const TArray<FString>& GetExpectedTablesForVersion(int32 Version);

	/** 在活跃写事务内将新库或 V1 库幂等升级至 V2，并保留全部 V1 旧表与旧数据。 */
	bool UpgradeToV2InTransaction(
		FSQLiteDatabase& TxDb,
		int32& InOutAttempts,
		bool& OutBusy,
		FString& OutError);

	/** 在同一连接上查询上一条 UPDATE/DELETE/INSERT 语句实际影响行数。 */
	bool QueryLastChangeCountInTx(FSQLiteDatabase& Db, int64& OutChanges, FString& OutError);

	/** 在事务内检查当前数据库是否携带 V1 遗留历史数据只读追溯标记（失败闭合）。 */
	bool IsLegacyV1ReadOnlyInTx(FSQLiteDatabase& Db, bool& OutReadOnly, FString& OutError);

	/** RAII 守卫：确保局部只读/检测用 FSQLiteDatabase 离开作用域前一定调用 Close()，防止引擎析构 checkf。 */
	struct FScopedSqliteDb
	{
		FSQLiteDatabase Db;
		~FScopedSqliteDb()
		{
			if (Db.IsValid())
			{
				Db.Close();
			}
		}
	};

	/** 生成可安全用于文件名的 UTC 时间戳（YYYYMMDD_HHMMSS_fff）。 */
	FString MakeFileTimestamp();

	/** 生成 ISO-8601 UTC 时间字符串用于表内审计时间列。 */
	FString MakeUtcIsoTimestamp();

	/** 向 Logs\storage.log 追加一条诊断日志（写入失败静默忽略，不干扰主错误返回）。 */
	void AppendStorageLog(const FHeroKillStoragePaths& Paths, const FString& Level, const FString& Message);

	/** 错误码与写失败结果构造辅助函数。 */
	EHeroKillStorageErrorCode ProbeStatusToStorageError(EHeroKillOpenProbeStatus Probe);
	FHeroKillStorageResult MakeWriteFailureResult(
		const FString& TargetPath,
		bool bBusy,
		bool bAccessDenied,
		int32 FoundHigherVersion,
		int32 AttemptsUsed,
		const FString& ErrorMsg);

	/** 配置连接基础 PRAGMA（foreign_keys = ON, busy_timeout = 0, journal_mode = DELETE）。 */
	bool ConfigureConnectionPragmas(FSQLiteDatabase& Db, FString& OutError);

	/** 在当前已打开连接（或活跃写事务）内查询实际 SchemaVersions 与 PRAGMA user_version 的最大版本号。 */
	bool QuerySchemaVersionInConnection(FSQLiteDatabase& Db, int32& OutVersion, FString& OutError);

	/** 注册兼容真实只读访问的 SQLite VFS 包装层（幂等，避免只读查询索取写句柄）。 */
	void EnsureReadOnlyCompatibleVfsRegistered();

	/** 重置/读取当前线程只读 VFS 最近一次底层 I/O 错误码（用于精确区分 SQLite quick_check 期间的真实 I/O 故障与文件损坏）。 */
	void ResetThreadReadVfsIoError();
	int32 GetThreadReadVfsIoError();

	/** 检查已存在文件是否处于未加锁、非只读且有写权限的可归档/替换状态。 */
	EHeroKillOpenProbeStatus CheckFileMoveable(const FString& FilePath, FString& OutError);

	/** 带有限次退避重试打开数据库连接，严格区分只读与写连接，按 OS 错误码分流锁、权限与 I/O 失败。 */
	EHeroKillOpenProbeStatus OpenDatabaseWithLockRetry(
		FSQLiteDatabase& Db,
		const FString& DbPath,
		ESQLiteDatabaseOpenMode OpenMode,
		int32 MaxRetries,
		int32 BaseDelayMs,
		int32& InOutAttemptsUsed,
		FString& OutError);

	/** 逐步执行无结果集 SQL 语句，并在遇到 SQLITE_BUSY 时按退避策略有限次重试。 */
	bool StepStatementWithRetry(
		FSQLitePreparedStatement& Statement,
		int32 MaxRetries,
		int32 BaseDelayMs,
		int32& InOutAttemptsUsed,
		bool& OutBusy,
		FString& OutError,
		const FSQLiteDatabase& Db);

	/** 直接根据 SQL 字符串准备并带重试执行无结果集语句。 */
	bool ExecuteSqlWithRetry(
		FSQLiteDatabase& Db,
		const TCHAR* Sql,
		int32 MaxRetries,
		int32 BaseDelayMs,
		int32& InOutAttemptsUsed,
		bool& OutBusy,
		FString& OutError);

	/** 在 BEGIN IMMEDIATE ... COMMIT 事务中执行写操作，遇锁退避重试，任意失败安全 ROLLBACK。 */
	bool ExecuteWriteTransaction(
		FSQLiteDatabase& Db,
		int32 MaxRetries,
		int32 BaseDelayMs,
		int32& OutAttemptsUsed,
		bool& OutBusy,
		FString& OutError,
		TFunctionRef<bool(FSQLiteDatabase&, int32&, bool&, FString&)> Body);

	/** 共用只读查询入口：只读打开不走写探针，准确区分锁冲突、访问拒绝与 I/O 故障。 */
	FHeroKillStorageResult RunReadWithConnection(
		bool bInitialized,
		const FHeroKillStoragePaths& Paths,
		const FHeroKillStorageOptions& Options,
		TFunctionRef<void(FSQLiteDatabase&, FHeroKillStorageResult&)> Body);

	/** 共用写事务入口：在同一个 BEGIN IMMEDIATE 事务内复核实际库版本后再执行业务写入。 */
	FHeroKillStorageResult RunWriteTransactionWithConnection(
		bool bInitialized,
		int32 ActiveVersion,
		const FHeroKillStoragePaths& Paths,
		const FHeroKillStorageOptions& Options,
		bool bRefreshBackupOnCommit,
		TFunctionRef<bool(FSQLiteDatabase&, int32&, bool&, FString&)> Body);

	/** 检验单个 SQLite 文件的访问状态、16 字节魔数头、quick_check 完整性、SchemaVersions 版本及 V1 表完备性。 */
	EHeroKillInspectStatus InspectDatabaseFile(
		const FString& FilePath,
		int32& OutFoundSchemaVersion,
		bool& OutHasAllV1Tables,
		FString& OutReason);

	/** 在单事务内复核版本并一次性建齐 V1 全部 10 张表、唯一约束与初始版本/默认档案行。 */
	bool InitializeV1SchemaAndSeed(
		FSQLiteDatabase& Db,
		int32 MaxRetries,
		int32 BaseDelayMs,
		int32& OutAttemptsUsed,
		bool& OutBusy,
		int32& OutFoundHigherVersion,
		FString& OutError);

	/** 通过 VACUUM INTO 创建临时一致性副本并验证完整性，再原子替换目标备份（失败时还原或保留上一份有效副本）。 */
	bool CreateVerifiedConsistencyBackup(
		FSQLiteDatabase& Db,
		const FHeroKillStoragePaths& Paths,
		const FString& BackupTargetPath,
		FString& OutError,
		bool bAllowExpectedOlderVersion = false,
		int32 ExpectedOlderVersion = 0);

	/** 写入、读取或清理跨重启待恢复状态标记（保存最近一次无有效备份时的坏库现场路径）。 */
	bool WritePendingRecoveryMarker(const FHeroKillStoragePaths& Paths, const FString& PreservedCorruptPath, FString& OutError);
	bool ReadPendingRecoveryMarker(const FHeroKillStoragePaths& Paths, FString& OutPreservedCorruptPath);
	bool ClearPendingRecoveryMarker(const FHeroKillStoragePaths& Paths, FString* OutError = nullptr);

	/** 仅从 Backups\ 扫描并恢复有效副本至主库路径（成功时自动清理待恢复标记）。 */
	bool TryRecoverFromExistingBackups(
		const FHeroKillStoragePaths& Paths,
		const FString& PreservedCorruptPath,
		FHeroKillStorageResult& InOutResult);

	/** 将确认损坏的主库保留至 Logs\ 并尝试从 Backups\ 恢复；无有效备份时落盘待恢复标记。 */
	bool PreserveCorruptAndRecover(
		const FHeroKillStoragePaths& Paths,
		FHeroKillStorageResult& InOutResult);

	/** 查询当前数据库的 SchemaVersion、现有表清单及核心表条目数。 */
	bool QuerySnapshotInfo(
		FSQLiteDatabase& Db,
		FHeroKillStorageSnapshotInfo& OutInfo,
		FString& OutError);

	/** 在活跃写事务内向 SealInventory 插入一条唯一印实例并返回自增 SealInstanceId。 */
	bool InsertSealInstanceInTx(
		FSQLiteDatabase& Db,
		const FString& SealId,
		EHeroKillSealCategory Category,
		int32 Star,
		int32 Level,
		const FString& Source,
		int64& OutInstanceId,
		int32& InOutAttempts,
		bool& OutBusy,
		FString& OutError,
		const struct FHeroKillGameDataSnapshot* Snapshot = nullptr,
		const struct FHeroKillProgressionConfig* Config = nullptr);
}
