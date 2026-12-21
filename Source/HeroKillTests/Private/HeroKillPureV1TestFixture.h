// 版权与工程归属：HeroKill
// 职责：提供 S26 与 S27 共用的独立纯 V1 十表建库夹具及双元数据/表列结构严校验函数（不含任何 V2 表或列）。
// 依赖：SQLiteCore 与 UE Core。
// 生命周期边界：仅限 HeroKillTests 自动化测试使用，测试数据库始终位于 Saved 隔离目录。

#pragma once

#include "CoreMinimal.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "SQLiteDatabase.h"

namespace HeroKillPureV1TestFixture
{
	/** 创建仅含原 V1 十张表与 V1 列结构的纯净旧版库；TargetVersion 支持 0 或 1，可选写入历史配装/印槽/自定义牌组与旧战绩。 */
	inline bool CreatePureV1Database(
		const FString& DbPath,
		int32 TargetVersion,
		const TCHAR* SettingKey = TEXT("Theme"),
		const TCHAR* SettingValue = TEXT("OldV1"),
		bool bSeedLoadoutsAndDecks = true)
	{
		if (TargetVersion != 0 && TargetVersion != 1)
		{
			return false;
		}
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(DbPath), true);
		IFileManager::Get().Delete(*DbPath, false, true);

		FSQLiteDatabase Db;
		if (!Db.Open(*DbPath, ESQLiteDatabaseOpenMode::ReadWriteCreate))
		{
			return false;
		}
		static const TCHAR* V1Ddl[] = {
			TEXT("CREATE TABLE SchemaVersions (Version INTEGER PRIMARY KEY NOT NULL, AppliedAt TEXT NOT NULL, Description TEXT NOT NULL);"),
			TEXT("CREATE TABLE PlayerProfiles (ProfileId TEXT PRIMARY KEY NOT NULL, DisplayName TEXT NOT NULL, ActiveLoadoutId INTEGER NOT NULL DEFAULT 0, ActiveDeckId TEXT NOT NULL DEFAULT '', CreatedAt TEXT NOT NULL, UpdatedAt TEXT NOT NULL);"),
			TEXT("CREATE TABLE GameSettings (SettingKey TEXT PRIMARY KEY NOT NULL, SettingValue TEXT NOT NULL, UpdatedAt TEXT NOT NULL);"),
			TEXT("CREATE TABLE HeroLoadouts (LoadoutId INTEGER PRIMARY KEY NOT NULL, Name TEXT NOT NULL, HeroId TEXT NOT NULL, ContentVersion TEXT NOT NULL, CreatedAt TEXT NOT NULL, UpdatedAt TEXT NOT NULL);"),
			TEXT("CREATE TABLE LoadoutSeals (LoadoutId INTEGER NOT NULL, SlotIndex INTEGER NOT NULL, SlotCategory INTEGER NOT NULL, CategorySlotIndex INTEGER NOT NULL, SealId TEXT NOT NULL, Level INTEGER NOT NULL DEFAULT 1, PRIMARY KEY (LoadoutId, SlotIndex), UNIQUE (LoadoutId, SlotIndex), UNIQUE (LoadoutId, SlotCategory, CategorySlotIndex), FOREIGN KEY (LoadoutId) REFERENCES HeroLoadouts(LoadoutId) ON DELETE CASCADE);"),
			TEXT("CREATE TABLE CustomDecks (DeckId TEXT PRIMARY KEY NOT NULL, DeckName TEXT NOT NULL, ContentVersion TEXT NOT NULL, ShuffleOnStart INTEGER NOT NULL DEFAULT 1, AllowDiscardRecycle INTEGER NOT NULL DEFAULT 1, UpdatedAt TEXT NOT NULL);"),
			TEXT("CREATE TABLE CustomDeckCards (DeckId TEXT NOT NULL, EntryOrder INTEGER NOT NULL, CardId TEXT NOT NULL, Suit INTEGER NOT NULL, Rank INTEGER NOT NULL, Copies INTEGER NOT NULL, PRIMARY KEY (DeckId, EntryOrder), FOREIGN KEY (DeckId) REFERENCES CustomDecks(DeckId) ON DELETE CASCADE);"),
			TEXT("CREATE TABLE BattleRecords (BattleId INTEGER PRIMARY KEY NOT NULL, RuleSetId TEXT NOT NULL, ContentVersion TEXT NOT NULL, AlgorithmVersion TEXT NOT NULL, BattleSeed INTEGER NOT NULL, Outcome TEXT NOT NULL, TotalRounds INTEGER NOT NULL DEFAULT 0, WinnerSeat INTEGER NOT NULL DEFAULT -1, Seat0HeroId TEXT NOT NULL, Seat1HeroId TEXT NOT NULL, LoadoutId INTEGER NOT NULL DEFAULT 0, CreatedAt TEXT NOT NULL);"),
			TEXT("CREATE TABLE BattleActions (BattleId INTEGER NOT NULL, ActionSeq INTEGER NOT NULL, ActorSeat INTEGER NOT NULL, ActionType TEXT NOT NULL, PayloadJson TEXT NOT NULL, ResultCode TEXT NOT NULL, PRIMARY KEY (BattleId, ActionSeq), UNIQUE (BattleId, ActionSeq), FOREIGN KEY (BattleId) REFERENCES BattleRecords(BattleId) ON DELETE CASCADE);"),
			TEXT("CREATE TABLE SkillStatistics (BattleId INTEGER NOT NULL, SourceKey TEXT NOT NULL, SourceId TEXT NOT NULL, SkillLevel INTEGER NOT NULL DEFAULT 0, EvalUnit TEXT NOT NULL, FinalThresholdBp INTEGER NOT NULL DEFAULT 0, TotalEvents INTEGER NOT NULL DEFAULT 0, ConditionPassed INTEGER NOT NULL DEFAULT 0, QuotaCostPassed INTEGER NOT NULL DEFAULT 0, ConfirmedOrForced INTEGER NOT NULL DEFAULT 0, EffectiveNaturalRolls INTEGER NOT NULL DEFAULT 0, NaturalSuccesses INTEGER NOT NULL DEFAULT 0, FinalEffectApplied INTEGER NOT NULL DEFAULT 0, PlayerDeclined INTEGER NOT NULL DEFAULT 0, TargetInvalidated INTEGER NOT NULL DEFAULT 0, ForcedTestCount INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (BattleId, SourceKey, SkillLevel, EvalUnit, FinalThresholdBp), FOREIGN KEY (BattleId) REFERENCES BattleRecords(BattleId) ON DELETE CASCADE);")
		};
		for (const TCHAR* Sql : V1Ddl)
		{
			if (!Db.Execute(Sql))
			{
				Db.Close();
				return false;
			}
		}

		bool bOk = Db.Execute(TEXT("INSERT INTO PlayerProfiles VALUES ('default', 'V1玩家', 1, 'DECK_V1_OLD', '2026-12-20T00:00:00Z', '2026-12-20T00:00:00Z');"));
		if (bOk && SettingKey != nullptr && SettingValue != nullptr)
		{
			FSQLitePreparedStatement SetStmt = Db.PrepareStatement(
				TEXT("INSERT INTO GameSettings VALUES ($k, $v, '2026-12-20T00:00:00Z');"));
			bOk = SetStmt.IsValid()
				&& SetStmt.SetBindingValueByName(TEXT("$k"), FString(SettingKey))
				&& SetStmt.SetBindingValueByName(TEXT("$v"), FString(SettingValue))
				&& SetStmt.Step() == ESQLitePreparedStatementStepResult::Done;
		}
		if (bOk && TargetVersion == 1)
		{
			bOk = Db.Execute(TEXT("INSERT INTO SchemaVersions VALUES (1, '2026-12-20T00:00:00Z', 'Pure V1');"));
		}
		if (bOk && bSeedLoadoutsAndDecks)
		{
			bOk = Db.Execute(TEXT("INSERT INTO HeroLoadouts VALUES (1, 'V1方案一', 'HERO_DEMO', '0.1.0', '2026-12-20T00:00:00Z', '2026-12-20T00:00:00Z');"))
				&& Db.Execute(TEXT("INSERT INTO HeroLoadouts VALUES (2, 'V1方案二', 'HERO_DEMO', '0.1.0', '2026-12-20T00:00:00Z', '2026-12-20T00:00:00Z');"))
				&& Db.Execute(TEXT("INSERT INTO LoadoutSeals VALUES (1, 0, 0, 0, 'MSEAL_DEMO_AEGIS', 1);"))
				&& Db.Execute(TEXT("INSERT INTO CustomDecks VALUES ('DECK_V1_OLD', 'V1旧牌组', '0.1.0', 1, 1, '2026-12-20T00:00:00Z');"))
				&& Db.Execute(TEXT("INSERT INTO CustomDeckCards VALUES ('DECK_V1_OLD', 0, 'CARD_DEMO_STRIKE', 0, 1, 4);"))
				&& Db.Execute(TEXT("INSERT INTO BattleRecords VALUES (41, 'R1', '0.1.0', '1.0', 999, 'Victory', 5, 0, 'HERO_DEMO', 'HERO_DEMO', 1, '2026-12-20T00:00:00Z');"));
		}
		bOk = bOk && Db.SetUserVersion(TargetVersion);
		Db.Close();
		return bOk;
	}

	/** 严校验数据库双版本元数据（user_version 与 SchemaVersions）、精确十张旧表且不含任何 V2 新表或扩展列。 */
	inline bool VerifyPureV1Structure(FSQLiteDatabase& Db, int32 ExpectedVersion, FString& OutError)
	{
		int32 UserVer = -1;
		if (!Db.GetUserVersion(UserVer) || UserVer != ExpectedVersion)
		{
			OutError = FString::Printf(TEXT("user_version 不符：预期 %d，实际 %d"), ExpectedVersion, UserVer);
			return false;
		}
		int32 TableVer = -1;
		const int64 VerRes = Db.Execute(TEXT("SELECT COALESCE(MAX(Version), 0) FROM SchemaVersions;"),
			[&TableVer](const FSQLitePreparedStatement& Row)
			{
				Row.GetColumnValueByIndex(0, TableVer);
				return ESQLitePreparedStatementExecuteRowResult::Stop;
			});
		if (VerRes == INDEX_NONE || TableVer != ExpectedVersion)
		{
			OutError = FString::Printf(TEXT("SchemaVersions 最大版本不符：预期 %d，实际 %d"), ExpectedVersion, TableVer);
			return false;
		}

		TSet<FString> ExpectedTables = {
			TEXT("SchemaVersions"), TEXT("PlayerProfiles"), TEXT("GameSettings"),
			TEXT("HeroLoadouts"), TEXT("LoadoutSeals"), TEXT("CustomDecks"),
			TEXT("CustomDeckCards"), TEXT("BattleRecords"), TEXT("BattleActions"),
			TEXT("SkillStatistics")
		};
		TSet<FString> ActualTables;
		const int64 TableRes = Db.Execute(
			TEXT("SELECT name FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%';"),
			[&ActualTables](const FSQLitePreparedStatement& Row)
			{
				FString Name;
				Row.GetColumnValueByIndex(0, Name);
				ActualTables.Add(MoveTemp(Name));
				return ESQLitePreparedStatementExecuteRowResult::Continue;
			});
		if (TableRes == INDEX_NONE || ActualTables.Num() != ExpectedTables.Num())
		{
			OutError = FString::Printf(TEXT("表数量不为纯 V1 十表：实际 %d"), ActualTables.Num());
			return false;
		}
		for (const FString& Expected : ExpectedTables)
		{
			if (!ActualTables.Contains(Expected))
			{
				OutError = FString::Printf(TEXT("缺少 V1 表 %s"), *Expected);
				return false;
			}
		}

		auto HasColumn = [&Db](const TCHAR* TableName, const TCHAR* ColName) -> bool
		{
			bool bFound = false;
			const FString Sql = FString::Printf(TEXT("PRAGMA table_info(%s);"), TableName);
			Db.Execute(*Sql, [&bFound, ColName](const FSQLitePreparedStatement& Row)
			{
				FString Name;
				if (Row.GetColumnValueByIndex(1, Name) && Name.Equals(ColName, ESearchCase::IgnoreCase))
				{
					bFound = true;
					return ESQLitePreparedStatementExecuteRowResult::Stop;
				}
				return ESQLitePreparedStatementExecuteRowResult::Continue;
			});
			return bFound;
		};
		static const TCHAR* ForbiddenProfileCols[] = { TEXT("Gold"), TEXT("Ingot"), TEXT("StarterGrantApplied") };
		for (const TCHAR* Col : ForbiddenProfileCols)
		{
			if (HasColumn(TEXT("PlayerProfiles"), Col))
			{
				OutError = FString::Printf(TEXT("纯 V1 PlayerProfiles 不应含 V2 列 %s"), Col);
				return false;
			}
		}
		static const TCHAR* ForbiddenBattleCols[] = { TEXT("PowerDiff"), TEXT("bIsSimulation"), TEXT("RewardGold"), TEXT("RewardIngot"), TEXT("RewardHeroShards"), TEXT("RewardSummaryJson") };
		for (const TCHAR* Col : ForbiddenBattleCols)
		{
			if (HasColumn(TEXT("BattleRecords"), Col))
			{
				OutError = FString::Printf(TEXT("纯 V1 BattleRecords 不应含 V2 列 %s"), Col);
				return false;
			}
		}
		OutError.Reset();
		return true;
	}
}
