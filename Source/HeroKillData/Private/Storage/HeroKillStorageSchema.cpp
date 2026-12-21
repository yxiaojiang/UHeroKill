// 版权与工程归属：HeroKill
// 职责：实现 V1 数据库十表一次性事务创建（含 SkillStatistics 等级键）、版本查询与语句/事务锁重试原语。
// 依赖：HeroKillStorageInternal.h、UE HAL 与 SQLiteCore。
// 生命周期边界：无状态 Schema 与事务辅助函数集，不持有持久数据库连接。

#include "Storage/HeroKillStorageInternal.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"

namespace HeroKillStorageInternal
{
	const TArray<FString>& GetExpectedV1Tables()
	{
		static const TArray<FString> Tables = {
			TEXT("SchemaVersions"),
			TEXT("PlayerProfiles"),
			TEXT("GameSettings"),
			TEXT("HeroLoadouts"),
			TEXT("LoadoutSeals"),
			TEXT("CustomDecks"),
			TEXT("CustomDeckCards"),
			TEXT("BattleRecords"),
			TEXT("BattleActions"),
			TEXT("SkillStatistics")
		};
		return Tables;
	}

	FString MakeFileTimestamp()
	{
		const FDateTime Now = FDateTime::UtcNow();
		return FString::Printf(
			TEXT("%04d%02d%02d_%02d%02d%02d_%03d"),
			Now.GetYear(), Now.GetMonth(), Now.GetDay(),
			Now.GetHour(), Now.GetMinute(), Now.GetSecond(), Now.GetMillisecond());
	}

	FString MakeUtcIsoTimestamp()
	{
		return FDateTime::UtcNow().ToIso8601();
	}

	void AppendStorageLog(const FHeroKillStoragePaths& Paths, const FString& Level, const FString& Message)
	{
		if (Paths.LogFilePath.IsEmpty())
		{
			return;
		}
		const FString Line = FString::Printf(TEXT("[%s] [%s] %s\n"), *MakeUtcIsoTimestamp(), *Level, *Message);
		FFileHelper::SaveStringToFile(
			Line,
			*Paths.LogFilePath,
			FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
			&IFileManager::Get(),
			FILEWRITE_Append);
	}

	bool ConfigureConnectionPragmas(FSQLiteDatabase& Db, FString& OutError)
	{
		if (!Db.Execute(TEXT("PRAGMA busy_timeout = 0;"))
			|| !Db.Execute(TEXT("PRAGMA foreign_keys = ON;"))
			|| !Db.Execute(TEXT("PRAGMA journal_mode = DELETE;")))
		{
			OutError = FString::Printf(TEXT("配置数据库运行参数失败：%s"), *Db.GetLastError());
			return false;
		}
		return true;
	}

	bool QuerySchemaVersionInConnection(FSQLiteDatabase& Db, int32& OutVersion, FString& OutError)
	{
		OutVersion = 0;
		if (!Db.IsValid())
		{
			OutError = TEXT("数据库未打开");
			return false;
		}

		int32 UserVersion = 0;
		Db.GetUserVersion(UserVersion);

		bool bHasSchemaTable = false;
		{
			// 显式 PrepareStatement 以规避 UE 5.4.3 FSQLiteDatabase::Execute 在 prepare 失败时返回 0 而非 INDEX_NONE 的问题。
			FSQLitePreparedStatement CheckStmt = Db.PrepareStatement(
				TEXT("SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = 'SchemaVersions' LIMIT 1;"));
			if (!CheckStmt.IsValid())
			{
				OutError = FString::Printf(TEXT("查询表目录失败：%s"), *Db.GetLastError());
				return false;
			}
			const int64 CheckTableRes = CheckStmt.Execute(
				[&bHasSchemaTable](const FSQLitePreparedStatement&)
				{
					bHasSchemaTable = true;
					return ESQLitePreparedStatementExecuteRowResult::Stop;
				});
			if (CheckTableRes == INDEX_NONE)
			{
				OutError = FString::Printf(TEXT("查询表目录失败：%s"), *Db.GetLastError());
				return false;
			}
		}

		int32 TableVersion = 0;
		if (bHasSchemaTable)
		{
			FSQLitePreparedStatement VerStmt = Db.PrepareStatement(
				TEXT("SELECT COALESCE(MAX(Version), 0) FROM SchemaVersions;"));
			if (!VerStmt.IsValid())
			{
				OutError = FString::Printf(TEXT("读取 SchemaVersions 失败：%s"), *Db.GetLastError());
				return false;
			}
			const int64 VerRes = VerStmt.Execute(
				[&TableVersion](const FSQLitePreparedStatement& Stmt)
				{
					Stmt.GetColumnValueByIndex(0, TableVersion);
					return ESQLitePreparedStatementExecuteRowResult::Stop;
				});
			if (VerRes == INDEX_NONE)
			{
				OutError = FString::Printf(TEXT("读取 SchemaVersions 失败：%s"), *Db.GetLastError());
				return false;
			}
		}

		OutVersion = FMath::Max(TableVersion, UserVersion);
		return true;
	}

	bool StepStatementWithRetry(
		FSQLitePreparedStatement& Statement,
		int32 MaxRetries,
		int32 BaseDelayMs,
		int32& InOutAttemptsUsed,
		bool& OutBusy,
		FString& OutError,
		const FSQLiteDatabase& Db)
	{
		OutBusy = false;
		if (!Statement.IsValid())
		{
			OutError = Db.GetLastError();
			return false;
		}

		const int32 ClampedRetries = FMath::Max(0, MaxRetries);
		const int32 ClampedBaseMs = FMath::Max(1, BaseDelayMs);
		for (int32 Attempt = 0; Attempt <= ClampedRetries; ++Attempt)
		{
			const ESQLitePreparedStatementStepResult StepResult = Statement.Step();
			if (StepResult == ESQLitePreparedStatementStepResult::Done || StepResult == ESQLitePreparedStatementStepResult::Row)
			{
				Statement.Reset();
				return true;
			}
			if (StepResult == ESQLitePreparedStatementStepResult::Busy)
			{
				Statement.Reset();
				if (Attempt < ClampedRetries)
				{
					++InOutAttemptsUsed;
					const float SleepSeconds = static_cast<float>(ClampedBaseMs * (1 << FMath::Min(Attempt, 4))) / 1000.0f;
					FPlatformProcess::Sleep(SleepSeconds);
					continue;
				}
				OutBusy = true;
				OutError = FString::Printf(TEXT("数据库正被另一连接占用（已退避重试 %d 次）"), InOutAttemptsUsed);
				return false;
			}

			OutError = Db.GetLastError();
			Statement.Reset();
			return false;
		}
		return false;
	}

	bool ExecuteSqlWithRetry(
		FSQLiteDatabase& Db,
		const TCHAR* Sql,
		int32 MaxRetries,
		int32 BaseDelayMs,
		int32& InOutAttemptsUsed,
		bool& OutBusy,
		FString& OutError)
	{
		FSQLitePreparedStatement Statement = Db.PrepareStatement(Sql);
		return StepStatementWithRetry(Statement, MaxRetries, BaseDelayMs, InOutAttemptsUsed, OutBusy, OutError, Db);
	}

	bool ExecuteWriteTransaction(
		FSQLiteDatabase& Db,
		int32 MaxRetries,
		int32 BaseDelayMs,
		int32& OutAttemptsUsed,
		bool& OutBusy,
		FString& OutError,
		TFunctionRef<bool(FSQLiteDatabase&, int32&, bool&, FString&)> Body)
	{
		OutAttemptsUsed = 0;
		OutBusy = false;
		if (!ExecuteSqlWithRetry(Db, TEXT("BEGIN IMMEDIATE;"), MaxRetries, BaseDelayMs, OutAttemptsUsed, OutBusy, OutError))
		{
			return false;
		}

		if (!Body(Db, OutAttemptsUsed, OutBusy, OutError))
		{
			int32 DummyAttempts = 0;
			bool bDummyBusy = false;
			FString DummyErr;
			ExecuteSqlWithRetry(Db, TEXT("ROLLBACK;"), 1, 5, DummyAttempts, bDummyBusy, DummyErr);
			return false;
		}

		if (!ExecuteSqlWithRetry(Db, TEXT("COMMIT;"), MaxRetries, BaseDelayMs, OutAttemptsUsed, OutBusy, OutError))
		{
			int32 DummyAttempts = 0;
			bool bDummyBusy = false;
			FString DummyErr;
			ExecuteSqlWithRetry(Db, TEXT("ROLLBACK;"), 1, 5, DummyAttempts, bDummyBusy, DummyErr);
			return false;
		}
		return true;
	}

	bool InitializeV1SchemaAndSeed(
		FSQLiteDatabase& Db,
		int32 MaxRetries,
		int32 BaseDelayMs,
		int32& OutAttemptsUsed,
		bool& OutBusy,
		int32& OutFoundHigherVersion,
		FString& OutError)
	{
		OutFoundHigherVersion = 0;

		static const TCHAR* V1DdlStatements[] = {
			TEXT("CREATE TABLE IF NOT EXISTS SchemaVersions (Version INTEGER PRIMARY KEY NOT NULL, AppliedAt TEXT NOT NULL, Description TEXT NOT NULL);"),
			TEXT("CREATE TABLE IF NOT EXISTS PlayerProfiles (ProfileId TEXT PRIMARY KEY NOT NULL, DisplayName TEXT NOT NULL, ActiveLoadoutId INTEGER NOT NULL DEFAULT 0, ActiveDeckId TEXT NOT NULL DEFAULT '', CreatedAt TEXT NOT NULL, UpdatedAt TEXT NOT NULL);"),
			TEXT("CREATE TABLE IF NOT EXISTS GameSettings (SettingKey TEXT PRIMARY KEY NOT NULL, SettingValue TEXT NOT NULL, UpdatedAt TEXT NOT NULL);"),
			TEXT("CREATE TABLE IF NOT EXISTS HeroLoadouts (LoadoutId INTEGER PRIMARY KEY NOT NULL, Name TEXT NOT NULL, HeroId TEXT NOT NULL, ContentVersion TEXT NOT NULL, CreatedAt TEXT NOT NULL, UpdatedAt TEXT NOT NULL);"),
			TEXT("CREATE TABLE IF NOT EXISTS LoadoutSeals (LoadoutId INTEGER NOT NULL, SlotIndex INTEGER NOT NULL, SlotCategory INTEGER NOT NULL, CategorySlotIndex INTEGER NOT NULL, SealId TEXT NOT NULL, Level INTEGER NOT NULL DEFAULT 1, PRIMARY KEY (LoadoutId, SlotIndex), UNIQUE (LoadoutId, SlotIndex), UNIQUE (LoadoutId, SlotCategory, CategorySlotIndex), FOREIGN KEY (LoadoutId) REFERENCES HeroLoadouts(LoadoutId) ON DELETE CASCADE);"),
			TEXT("CREATE TABLE IF NOT EXISTS CustomDecks (DeckId TEXT PRIMARY KEY NOT NULL, DeckName TEXT NOT NULL, ContentVersion TEXT NOT NULL, ShuffleOnStart INTEGER NOT NULL DEFAULT 1, AllowDiscardRecycle INTEGER NOT NULL DEFAULT 1, UpdatedAt TEXT NOT NULL);"),
			TEXT("CREATE TABLE IF NOT EXISTS CustomDeckCards (DeckId TEXT NOT NULL, EntryOrder INTEGER NOT NULL, CardId TEXT NOT NULL, Suit INTEGER NOT NULL, Rank INTEGER NOT NULL, Copies INTEGER NOT NULL, PRIMARY KEY (DeckId, EntryOrder), FOREIGN KEY (DeckId) REFERENCES CustomDecks(DeckId) ON DELETE CASCADE);"),
			TEXT("CREATE TABLE IF NOT EXISTS BattleRecords (BattleId INTEGER PRIMARY KEY NOT NULL, RuleSetId TEXT NOT NULL, ContentVersion TEXT NOT NULL, AlgorithmVersion TEXT NOT NULL, BattleSeed INTEGER NOT NULL, Outcome TEXT NOT NULL, TotalRounds INTEGER NOT NULL DEFAULT 0, WinnerSeat INTEGER NOT NULL DEFAULT -1, Seat0HeroId TEXT NOT NULL, Seat1HeroId TEXT NOT NULL, LoadoutId INTEGER NOT NULL DEFAULT 0, CreatedAt TEXT NOT NULL);"),
			TEXT("CREATE TABLE IF NOT EXISTS BattleActions (BattleId INTEGER NOT NULL, ActionSeq INTEGER NOT NULL, ActorSeat INTEGER NOT NULL, ActionType TEXT NOT NULL, PayloadJson TEXT NOT NULL, ResultCode TEXT NOT NULL, PRIMARY KEY (BattleId, ActionSeq), UNIQUE (BattleId, ActionSeq), FOREIGN KEY (BattleId) REFERENCES BattleRecords(BattleId) ON DELETE CASCADE);"),
			TEXT("CREATE TABLE IF NOT EXISTS SkillStatistics (BattleId INTEGER NOT NULL, SourceKey TEXT NOT NULL, SourceId TEXT NOT NULL, SkillLevel INTEGER NOT NULL DEFAULT 0, EvalUnit TEXT NOT NULL, FinalThresholdBp INTEGER NOT NULL DEFAULT 0, TotalEvents INTEGER NOT NULL DEFAULT 0, ConditionPassed INTEGER NOT NULL DEFAULT 0, QuotaCostPassed INTEGER NOT NULL DEFAULT 0, ConfirmedOrForced INTEGER NOT NULL DEFAULT 0, EffectiveNaturalRolls INTEGER NOT NULL DEFAULT 0, NaturalSuccesses INTEGER NOT NULL DEFAULT 0, FinalEffectApplied INTEGER NOT NULL DEFAULT 0, PlayerDeclined INTEGER NOT NULL DEFAULT 0, TargetInvalidated INTEGER NOT NULL DEFAULT 0, ForcedTestCount INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (BattleId, SourceKey, SkillLevel, EvalUnit, FinalThresholdBp), FOREIGN KEY (BattleId) REFERENCES BattleRecords(BattleId) ON DELETE CASCADE);")
		};

		return ExecuteWriteTransaction(
			Db, MaxRetries, BaseDelayMs, OutAttemptsUsed, OutBusy, OutError,
			[&OutFoundHigherVersion](FSQLiteDatabase& TxDb, int32& InOutAttempts, bool& bBusy, FString& TxError) -> bool
			{
				// 事务内再次核对版本，杜绝写锁获取前被另一连接悄然升版后覆写。
				int32 ActualVersion = 0;
				if (!QuerySchemaVersionInConnection(TxDb, ActualVersion, TxError))
				{
					return false;
				}
				if (ActualVersion > CurrentSchemaVersion)
				{
					OutFoundHigherVersion = ActualVersion;
					TxError = FString::Printf(
						TEXT("事务内检测到高版本库（v%d > 支持 v%d），拒绝初始化或降级写入"),
						ActualVersion, CurrentSchemaVersion);
					return false;
				}

				for (const TCHAR* Ddl : V1DdlStatements)
				{
					if (!ExecuteSqlWithRetry(TxDb, Ddl, 2, 10, InOutAttempts, bBusy, TxError))
					{
						return false;
					}
				}

				const FString NowIso = MakeUtcIsoTimestamp();
				{
					FSQLitePreparedStatement VerStmt = TxDb.PrepareStatement(
						TEXT("INSERT OR IGNORE INTO SchemaVersions (Version, AppliedAt, Description) VALUES ($ver, $ts, $desc);"));
					if (!VerStmt.IsValid()
						|| !VerStmt.SetBindingValueByName(TEXT("$ver"), 1)
						|| !VerStmt.SetBindingValueByName(TEXT("$ts"), NowIso)
						|| !VerStmt.SetBindingValueByName(TEXT("$desc"), FString(TEXT("HeroKill V1 initial full schema"))))
					{
						TxError = TxDb.GetLastError();
						return false;
					}
					if (!StepStatementWithRetry(VerStmt, 2, 10, InOutAttempts, bBusy, TxError, TxDb))
					{
						return false;
					}
				}

				{
					FSQLitePreparedStatement ProfStmt = TxDb.PrepareStatement(
						TEXT("INSERT OR IGNORE INTO PlayerProfiles (ProfileId, DisplayName, ActiveLoadoutId, ActiveDeckId, CreatedAt, UpdatedAt) VALUES ($id, $name, 0, '', $c, $u);"));
					if (!ProfStmt.IsValid()
						|| !ProfStmt.SetBindingValueByName(TEXT("$id"), FString(TEXT("default")))
						|| !ProfStmt.SetBindingValueByName(TEXT("$name"), FString(TEXT("本地玩家")))
						|| !ProfStmt.SetBindingValueByName(TEXT("$c"), NowIso)
						|| !ProfStmt.SetBindingValueByName(TEXT("$u"), NowIso))
					{
						TxError = TxDb.GetLastError();
						return false;
					}
					if (!StepStatementWithRetry(ProfStmt, 2, 10, InOutAttempts, bBusy, TxError, TxDb))
					{
						return false;
					}
				}

				if (!UpgradeToV2InTransaction(TxDb, InOutAttempts, bBusy, TxError))
				{
					return false;
				}

				const FString UserVersionSql = FString::Printf(TEXT("PRAGMA user_version = %d;"), CurrentSchemaVersion);
				if (!ExecuteSqlWithRetry(TxDb, *UserVersionSql, 2, 10, InOutAttempts, bBusy, TxError))
				{
					return false;
				}
				return true;
			});
	}

	bool QuerySnapshotInfo(FSQLiteDatabase& Db, FHeroKillStorageSnapshotInfo& OutInfo, FString& OutError)
	{
		OutInfo = {};
		if (!Db.IsValid())
		{
			OutError = TEXT("数据库未打开");
			return false;
		}

		const int64 TablesRes = Db.Execute(
			TEXT("SELECT name FROM sqlite_master WHERE type = 'table' AND name NOT LIKE 'sqlite_%' ORDER BY name ASC;"),
			[&OutInfo](const FSQLitePreparedStatement& Stmt)
			{
				FString Name;
				if (Stmt.GetColumnValueByIndex(0, Name))
				{
					OutInfo.ExistingTables.Add(Name);
				}
				return ESQLitePreparedStatementExecuteRowResult::Continue;
			});
		if (TablesRes == INDEX_NONE)
		{
			OutError = Db.GetLastError();
			return false;
		}

		Db.Execute(
			TEXT("SELECT COALESCE(MAX(Version), 0) FROM SchemaVersions;"),
			[&OutInfo](const FSQLitePreparedStatement& Stmt)
			{
				Stmt.GetColumnValueByIndex(0, OutInfo.SchemaVersion);
				return ESQLitePreparedStatementExecuteRowResult::Stop;
			});
		Db.Execute(
			TEXT("SELECT ProfileId FROM PlayerProfiles ORDER BY CreatedAt ASC LIMIT 1;"),
			[&OutInfo](const FSQLitePreparedStatement& Stmt)
			{
				Stmt.GetColumnValueByIndex(0, OutInfo.DefaultProfileId);
				return ESQLitePreparedStatementExecuteRowResult::Stop;
			});
		Db.Execute(
			TEXT("SELECT COUNT(*) FROM HeroLoadouts;"),
			[&OutInfo](const FSQLitePreparedStatement& Stmt)
			{
				Stmt.GetColumnValueByIndex(0, OutInfo.LoadoutCount);
				return ESQLitePreparedStatementExecuteRowResult::Stop;
			});
		Db.Execute(
			TEXT("SELECT COUNT(*) FROM CustomDecks;"),
			[&OutInfo](const FSQLitePreparedStatement& Stmt)
			{
				Stmt.GetColumnValueByIndex(0, OutInfo.CustomDeckCount);
				return ESQLitePreparedStatementExecuteRowResult::Stop;
			});
		Db.Execute(
			TEXT("SELECT COUNT(*) FROM BattleRecords;"),
			[&OutInfo](const FSQLitePreparedStatement& Stmt)
			{
				Stmt.GetColumnValueByIndex(0, OutInfo.BattleRecordCount);
				return ESQLitePreparedStatementExecuteRowResult::Stop;
			});
		return true;
	}
}
