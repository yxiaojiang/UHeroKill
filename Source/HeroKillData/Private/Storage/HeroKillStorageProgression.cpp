// 版权与工程归属：HeroKill
// 职责：实现 V2 养成与战绩表结构、分版本表清单、纯 V1→V2 无损迁移（保留旧表/旧数据/不臆造发印）与单调局号查询。
// 依赖：HeroKillStorageInternal.h 与 SQLiteCore。
// 生命周期边界：独立编译单元，不膨胀 HeroKillStorageService.cpp 与 HeroKillStorageRecovery.cpp。

#include "Storage/HeroKillStorageInternal.h"

namespace HeroKillStorageInternal
{
	namespace
	{
		bool HasTableColumn(FSQLiteDatabase& Db, const TCHAR* TableName, const TCHAR* ColumnName)
		{
			const FString Sql = FString::Printf(TEXT("PRAGMA table_info(%s);"), TableName);
			bool bFound = false;
			Db.Execute(*Sql, [&bFound, ColumnName](const FSQLitePreparedStatement& Stmt)
			{
				FString Name;
				if (Stmt.GetColumnValueByIndex(1, Name) && Name.Equals(ColumnName, ESearchCase::IgnoreCase))
				{
					bFound = true;
					return ESQLitePreparedStatementExecuteRowResult::Stop;
				}
				return ESQLitePreparedStatementExecuteRowResult::Continue;
			});
			return bFound;
		}

		bool EnsureColumnExists(
			FSQLiteDatabase& TxDb,
			const TCHAR* TableName,
			const TCHAR* ColumnName,
			const TCHAR* AlterSql,
			int32& InOutAttempts,
			bool& OutBusy,
			FString& OutError)
		{
			if (HasTableColumn(TxDb, TableName, ColumnName))
			{
				return true;
			}
			return ExecuteSqlWithRetry(TxDb, AlterSql, 2, 10, InOutAttempts, OutBusy, OutError);
		}
	}

	const TArray<FString>& GetExpectedV2Tables()
	{
		static const TArray<FString> Tables = {
			// V1 十表（迁移后只读保留，绝不删除）
			TEXT("SchemaVersions"),
			TEXT("PlayerProfiles"),
			TEXT("GameSettings"),
			TEXT("HeroLoadouts"),
			TEXT("LoadoutSeals"),
			TEXT("CustomDecks"),
			TEXT("CustomDeckCards"),
			TEXT("BattleRecords"),
			TEXT("BattleActions"),
			TEXT("SkillStatistics"),
			// V2 养成与多人战绩扩展表
			TEXT("HeroRoster"),
			TEXT("MaterialInventory"),
			TEXT("SealInventory"),
			TEXT("HeroEquippedSeals"),
			TEXT("RoomPresets"),
			TEXT("BattleParticipants")
		};
		return Tables;
	}

	const TArray<FString>& GetExpectedTablesForVersion(int32 Version)
	{
		if (Version >= 2)
		{
			return GetExpectedV2Tables();
		}
		return GetExpectedV1Tables();
	}

	bool QueryLastChangeCountInTx(FSQLiteDatabase& Db, int64& OutChanges, FString& OutError)
	{
		OutChanges = -1;
		FSQLitePreparedStatement Stmt = Db.PrepareStatement(TEXT("SELECT changes();"));
		if (!Stmt.IsValid())
		{
			OutError = Db.GetLastError();
			return false;
		}
		const int64 Res = Stmt.Execute([&OutChanges](const FSQLitePreparedStatement& Row)
		{
			Row.GetColumnValueByIndex(0, OutChanges);
			return ESQLitePreparedStatementExecuteRowResult::Stop;
		});
		if (Res == INDEX_NONE)
		{
			OutError = Db.GetLastError();
			return false;
		}
		return true;
	}

	bool IsLegacyV1ReadOnlyInTx(FSQLiteDatabase& Db, bool& OutReadOnly, FString& OutError)
	{
		OutReadOnly = false;
		// 同时检查受保护的 GameSettings 标记与 SchemaVersions 内部审计标记，避免任一处被篡改或绕过。
		FSQLitePreparedStatement SettingStmt = Db.PrepareStatement(
			TEXT("SELECT SettingValue FROM GameSettings WHERE SettingKey = 'LegacyV1ReadOnly' LIMIT 1;"));
		if (!SettingStmt.IsValid())
		{
			OutError = Db.GetLastError();
			return false;
		}
		FString LegacyFlag;
		const int64 SettingRes = SettingStmt.Execute([&LegacyFlag](const FSQLitePreparedStatement& Stmt)
		{
			Stmt.GetColumnValueByIndex(0, LegacyFlag);
			return ESQLitePreparedStatementExecuteRowResult::Stop;
		});
		if (SettingRes == INDEX_NONE)
		{
			OutError = Db.GetLastError();
			return false;
		}
		if (LegacyFlag == TEXT("1"))
		{
			OutReadOnly = true;
			return true;
		}

		FSQLitePreparedStatement VerStmt = Db.PrepareStatement(
			TEXT("SELECT 1 FROM SchemaVersions WHERE Description LIKE '%[legacy_readonly=1]%' LIMIT 1;"));
		if (!VerStmt.IsValid())
		{
			OutError = Db.GetLastError();
			return false;
		}
		const int64 VerRes = VerStmt.Execute([&OutReadOnly](const FSQLitePreparedStatement&)
		{
			OutReadOnly = true;
			return ESQLitePreparedStatementExecuteRowResult::Stop;
		});
		if (VerRes == INDEX_NONE)
		{
			OutError = Db.GetLastError();
			return false;
		}
		return true;
	}

	bool UpgradeToV2InTransaction(
		FSQLiteDatabase& TxDb,
		int32& InOutAttempts,
		bool& OutBusy,
		FString& OutError)
	{
		// 1. 扩展 PlayerProfiles（金币、元宝与首次福利幂等标记）
		if (!EnsureColumnExists(TxDb, TEXT("PlayerProfiles"), TEXT("Gold"),
				TEXT("ALTER TABLE PlayerProfiles ADD COLUMN Gold INTEGER NOT NULL DEFAULT 0;"), InOutAttempts, OutBusy, OutError)
			|| !EnsureColumnExists(TxDb, TEXT("PlayerProfiles"), TEXT("Ingot"),
				TEXT("ALTER TABLE PlayerProfiles ADD COLUMN Ingot INTEGER NOT NULL DEFAULT 0;"), InOutAttempts, OutBusy, OutError)
			|| !EnsureColumnExists(TxDb, TEXT("PlayerProfiles"), TEXT("StarterGrantApplied"),
				TEXT("ALTER TABLE PlayerProfiles ADD COLUMN StarterGrantApplied INTEGER NOT NULL DEFAULT 0;"), InOutAttempts, OutBusy, OutError))
		{
			return false;
		}

		// 2. 扩展 BattleRecords（战力差、结算类型、奖励元数据、是否模拟局）
		if (!EnsureColumnExists(TxDb, TEXT("BattleRecords"), TEXT("PowerDiff"),
				TEXT("ALTER TABLE BattleRecords ADD COLUMN PowerDiff INTEGER NOT NULL DEFAULT 0;"), InOutAttempts, OutBusy, OutError)
			|| !EnsureColumnExists(TxDb, TEXT("BattleRecords"), TEXT("bIsSimulation"),
				TEXT("ALTER TABLE BattleRecords ADD COLUMN bIsSimulation INTEGER NOT NULL DEFAULT 0;"), InOutAttempts, OutBusy, OutError)
			|| !EnsureColumnExists(TxDb, TEXT("BattleRecords"), TEXT("RewardGold"),
				TEXT("ALTER TABLE BattleRecords ADD COLUMN RewardGold INTEGER NOT NULL DEFAULT 0;"), InOutAttempts, OutBusy, OutError)
			|| !EnsureColumnExists(TxDb, TEXT("BattleRecords"), TEXT("RewardIngot"),
				TEXT("ALTER TABLE BattleRecords ADD COLUMN RewardIngot INTEGER NOT NULL DEFAULT 0;"), InOutAttempts, OutBusy, OutError)
			|| !EnsureColumnExists(TxDb, TEXT("BattleRecords"), TEXT("RewardHeroShards"),
				TEXT("ALTER TABLE BattleRecords ADD COLUMN RewardHeroShards INTEGER NOT NULL DEFAULT 0;"), InOutAttempts, OutBusy, OutError)
			|| !EnsureColumnExists(TxDb, TEXT("BattleRecords"), TEXT("RewardSummaryJson"),
				TEXT("ALTER TABLE BattleRecords ADD COLUMN RewardSummaryJson TEXT NOT NULL DEFAULT '';"), InOutAttempts, OutBusy, OutError))
		{
			return false;
		}

		// 3. 创建 V2 新增六表（HeroEquippedSeals.SealInstanceId UNIQUE 硬防一印多装）
		static const TCHAR* V2DdlStatements[] = {
			TEXT("CREATE TABLE IF NOT EXISTS HeroRoster (HeroId TEXT PRIMARY KEY NOT NULL, Star INTEGER NOT NULL DEFAULT 1, Level INTEGER NOT NULL DEFAULT 1, Shards INTEGER NOT NULL DEFAULT 0, Unlocked INTEGER NOT NULL DEFAULT 1, UpdatedAt TEXT NOT NULL);"),
			TEXT("CREATE TABLE IF NOT EXISTS MaterialInventory (MaterialId TEXT PRIMARY KEY NOT NULL, Quantity INTEGER NOT NULL DEFAULT 0, UpdatedAt TEXT NOT NULL);"),
			TEXT("CREATE TABLE IF NOT EXISTS SealInventory (SealInstanceId INTEGER PRIMARY KEY AUTOINCREMENT, SealId TEXT NOT NULL, Category INTEGER NOT NULL, Star INTEGER NOT NULL DEFAULT 1, Level INTEGER NOT NULL DEFAULT 1, ObtainedSource TEXT NOT NULL DEFAULT '', ObtainedAt TEXT NOT NULL);"),
			TEXT("CREATE TABLE IF NOT EXISTS HeroEquippedSeals (HeroId TEXT NOT NULL, SlotCategory INTEGER NOT NULL, SlotIndex INTEGER NOT NULL, SealInstanceId INTEGER NOT NULL UNIQUE, PRIMARY KEY (HeroId, SlotCategory, SlotIndex), FOREIGN KEY (HeroId) REFERENCES HeroRoster(HeroId) ON DELETE CASCADE, FOREIGN KEY (SealInstanceId) REFERENCES SealInventory(SealInstanceId) ON DELETE RESTRICT);"),
			TEXT("CREATE TABLE IF NOT EXISTS RoomPresets (PresetId TEXT PRIMARY KEY NOT NULL, PresetName TEXT NOT NULL, PlayerCount INTEGER NOT NULL DEFAULT 2, FirstActiveSeat INTEGER NOT NULL DEFAULT 0, MaxRounds INTEGER NOT NULL DEFAULT 100, ConfigJson TEXT NOT NULL, UpdatedAt TEXT NOT NULL);"),
			TEXT("CREATE TABLE IF NOT EXISTS BattleParticipants (BattleId INTEGER NOT NULL, Seat INTEGER NOT NULL, HeroId TEXT NOT NULL, Faction TEXT NOT NULL, bIsHuman INTEGER NOT NULL DEFAULT 0, Star INTEGER NOT NULL DEFAULT 1, Level INTEGER NOT NULL DEFAULT 1, PowerScore INTEGER NOT NULL DEFAULT 0, bSurvived INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (BattleId, Seat), FOREIGN KEY (BattleId) REFERENCES BattleRecords(BattleId) ON DELETE CASCADE);")
		};
		for (const TCHAR* Ddl : V2DdlStatements)
		{
			if (!ExecuteSqlWithRetry(TxDb, Ddl, 2, 10, InOutAttempts, OutBusy, OutError))
			{
				return false;
			}
		}

		// 4. 首次福利单次幂等发放（仅在 StarterGrantApplied = 0 时执行一次；绝不臆造发印或任选配装）
		const FString NowIso = MakeUtcIsoTimestamp();
		{
			int32 StarterApplied = 1;
			FSQLitePreparedStatement StarterStmt = TxDb.PrepareStatement(
				TEXT("SELECT COALESCE(StarterGrantApplied, 0) FROM PlayerProfiles WHERE ProfileId = 'default' LIMIT 1;"));
			if (!StarterStmt.IsValid())
			{
				OutError = TxDb.GetLastError();
				return false;
			}
			const int64 StarterRes = StarterStmt.Execute(
				[&StarterApplied](const FSQLitePreparedStatement& Stmt)
				{
					Stmt.GetColumnValueByIndex(0, StarterApplied);
					return ESQLitePreparedStatementExecuteRowResult::Stop;
				});
			if (StarterRes == INDEX_NONE)
			{
				OutError = TxDb.GetLastError();
				return false;
			}
			if (StarterApplied == 0)
			{
				FSQLitePreparedStatement GrantStmt = TxDb.PrepareStatement(
					TEXT("UPDATE PlayerProfiles SET Gold = Gold + 500, Ingot = Ingot + 50, StarterGrantApplied = 1, UpdatedAt = $ts WHERE ProfileId = 'default' AND StarterGrantApplied = 0;"));
				int64 Changes = 0;
				if (!GrantStmt.IsValid()
					|| !GrantStmt.SetBindingValueByName(TEXT("$ts"), NowIso)
					|| !StepStatementWithRetry(GrantStmt, 2, 10, InOutAttempts, OutBusy, OutError, TxDb)
					|| !QueryLastChangeCountInTx(TxDb, Changes, OutError)
					|| Changes != 1)
				{
					OutError = OutError.IsEmpty() ? TEXT("首次福利幂等发放未更新预期档案行") : OutError;
					return false;
				}
			}
		}

		// 5. 若从已有历史配装或自定义牌组的 V1 库迁移而来，双处记录只读追溯标记（不影响新建 V2 演示库回归）
		bool bHasLegacyData = false;
		{
			auto QueryCount = [&TxDb, &OutError](const TCHAR* Sql, int64& OutCount) -> bool
			{
				OutCount = 0;
				FSQLitePreparedStatement Stmt = TxDb.PrepareStatement(Sql);
				if (!Stmt.IsValid())
				{
					OutError = TxDb.GetLastError();
					return false;
				}
				const int64 Res = Stmt.Execute([&OutCount](const FSQLitePreparedStatement& Row)
				{
					Row.GetColumnValueByIndex(0, OutCount);
					return ESQLitePreparedStatementExecuteRowResult::Stop;
				});
				if (Res == INDEX_NONE)
				{
					OutError = TxDb.GetLastError();
					return false;
				}
				return true;
			};

			int64 ExistingLoadoutCount = 0;
			int64 ExistingDeckCount = 0;
			if (!QueryCount(TEXT("SELECT COUNT(*) FROM HeroLoadouts;"), ExistingLoadoutCount)
				|| !QueryCount(TEXT("SELECT COUNT(*) FROM CustomDecks;"), ExistingDeckCount))
			{
				return false;
			}
			bHasLegacyData = (ExistingLoadoutCount > 0 || ExistingDeckCount > 0);
			if (bHasLegacyData)
			{
				FSQLitePreparedStatement MarkerStmt = TxDb.PrepareStatement(
					TEXT("INSERT OR REPLACE INTO GameSettings (SettingKey, SettingValue, UpdatedAt) VALUES ('LegacyV1ReadOnly', '1', $ts);"));
				if (!MarkerStmt.IsValid()
					|| !MarkerStmt.SetBindingValueByName(TEXT("$ts"), NowIso)
					|| !StepStatementWithRetry(MarkerStmt, 2, 10, InOutAttempts, OutBusy, OutError, TxDb))
				{
					OutError = OutError.IsEmpty() ? TxDb.GetLastError() : OutError;
					return false;
				}
			}
		}

		// 6. 登记 V2 SchemaVersions 行（含只读迁移审计标记）
		{
			const FString VersionDesc = bHasLegacyData
				? FString(TEXT("HeroKill V2 progression, unique seals, and BattleId settlement [legacy_readonly=1]"))
				: FString(TEXT("HeroKill V2 progression, unique seals, and BattleId settlement"));
			FSQLitePreparedStatement VerStmt = TxDb.PrepareStatement(
				TEXT("INSERT OR IGNORE INTO SchemaVersions (Version, AppliedAt, Description) VALUES ($ver, $ts, $desc);"));
			if (!VerStmt.IsValid()
				|| !VerStmt.SetBindingValueByName(TEXT("$ver"), CurrentSchemaVersion)
				|| !VerStmt.SetBindingValueByName(TEXT("$ts"), NowIso)
				|| !VerStmt.SetBindingValueByName(TEXT("$desc"), VersionDesc))
			{
				OutError = TxDb.GetLastError();
				return false;
			}
			if (!StepStatementWithRetry(VerStmt, 2, 10, InOutAttempts, OutBusy, OutError, TxDb))
			{
				return false;
			}
		}

		return true;
	}
}

FHeroKillStorageResult FHeroKillStorageService::QueryNextBattleId(int64& OutNextBattleId)
{
	OutNextBattleId = 1;
	return HeroKillStorageInternal::RunReadWithConnection(
		IsOpen(),
		GetPaths(),
		GetOptions(),
		[&OutNextBattleId](FSQLiteDatabase& Db, FHeroKillStorageResult& Result)
		{
			int64 MaxId = 0;
			const int64 ExecRes = Db.Execute(
				TEXT("SELECT COALESCE(MAX(BattleId), 0) FROM BattleRecords;"),
				[&MaxId](const FSQLitePreparedStatement& Stmt)
				{
					Stmt.GetColumnValueByIndex(0, MaxId);
					return ESQLitePreparedStatementExecuteRowResult::Stop;
				});
			if (ExecRes == INDEX_NONE)
			{
				Result.bSuccess = false;
				Result.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
				Result.Message = FString::Printf(TEXT("查询最大局号失败：%s"), *Db.GetLastError());
				return;
			}
			OutNextBattleId = FMath::Max<int64>(1, MaxId + 1);
			Result.bSuccess = true;
		});
}
