// 版权与工程归属：HeroKill
// 职责：实现英雄配装（HeroLoadouts 与 LoadoutSeals）的事务读写、列表查询、删除与静态数据重校验入口。
// 依赖：HeroKillStorageService.h、HeroKillStorageInternal.h 与 HeroKillLoadoutValidator.h。
// 生命周期边界：通过 FHeroKillStorageService 共用读写连接原语执行短连接事务，失败完整回滚。

#include "Storage/HeroKillStorageService.h"

#include "Storage/HeroKillLoadoutValidator.h"
#include "Storage/HeroKillStorageInternal.h"

int32 FHeroKillStorageService::EncodeUnifiedSlotIndex(EHeroKillSealCategory Category, int32 CategorySlotIndex)
{
	return Category == EHeroKillSealCategory::Main
		? CategorySlotIndex
		: HeroKillStorageInternal::SupportSlotIndexOffset + CategorySlotIndex;
}

FHeroKillStorageResult FHeroKillStorageService::SaveLoadout(const FHeroKillSavedLoadout& Loadout)
{
	using namespace HeroKillStorageInternal;

	const FHeroKillStoragePaths& Paths = GetPaths();
	const FHeroKillStorageOptions& Options = GetOptions();

	if (Loadout.LoadoutId <= 0 || Loadout.Name.IsEmpty() || Loadout.HeroId.IsEmpty())
	{
		FHeroKillStorageResult Result;
		Result.TargetPath = Paths.DatabasePath;
		Result.SupportedSchemaVersion = SupportedSchemaVersion;
		Result.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
		Result.Message = TEXT("保存配装失败：LoadoutId 必须大于 0 且名称与 HeroId 不得为空");
		return Result;
	}
	for (const FHeroKillSealSlot& Slot : Loadout.Slots)
	{
		if (Slot.SlotIndex < 0 || Slot.SlotIndex >= SupportSlotIndexOffset)
		{
			FHeroKillStorageResult Result;
			Result.TargetPath = Paths.DatabasePath;
			Result.SupportedSchemaVersion = SupportedSchemaVersion;
			Result.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
			Result.Message = FString::Printf(TEXT("保存配装失败：槽位编号 %d 超出合法编码区间 [0, %d)"), Slot.SlotIndex, SupportSlotIndexOffset);
			return Result;
		}
	}

	FHeroKillStorageResult Result = RunWriteTransactionWithConnection(
		IsOpen(), GetActiveSchemaVersion(), Paths, Options, true,
		[&](FSQLiteDatabase& TxDb, int32& InOutAttempts, bool& bTxBusy, FString& Err) -> bool
		{
			// 保护从 V1 迁移而来的历史遗留配装只读可追溯，查询异常按失败闭合处理。
			bool bLegacyReadOnly = false;
			if (!IsLegacyV1ReadOnlyInTx(TxDb, bLegacyReadOnly, Err))
			{
				Err = Err.IsEmpty() ? TEXT("核验 V1 遗留只读状态失败") : Err;
				return false;
			}
			if (bLegacyReadOnly)
			{
				Err = TEXT("当前数据库含 V1 迁移遗留历史配装或牌组，已设为只读追溯，拒绝覆写");
				return false;
			}

			const FString NowIso = MakeUtcIsoTimestamp();
			{
				FSQLitePreparedStatement Upsert = TxDb.PrepareStatement(
					TEXT("INSERT INTO HeroLoadouts (LoadoutId, Name, HeroId, ContentVersion, CreatedAt, UpdatedAt) "
						"VALUES ($id, $name, $hero, $ver, $created, $updated) "
						"ON CONFLICT(LoadoutId) DO UPDATE SET Name = excluded.Name, HeroId = excluded.HeroId, ContentVersion = excluded.ContentVersion, UpdatedAt = excluded.UpdatedAt;"));
				if (!Upsert.IsValid()
					|| !Upsert.SetBindingValueByName(TEXT("$id"), Loadout.LoadoutId)
					|| !Upsert.SetBindingValueByName(TEXT("$name"), Loadout.Name)
					|| !Upsert.SetBindingValueByName(TEXT("$hero"), Loadout.HeroId)
					|| !Upsert.SetBindingValueByName(TEXT("$ver"), Loadout.ContentVersion)
					|| !Upsert.SetBindingValueByName(TEXT("$created"), NowIso)
					|| !Upsert.SetBindingValueByName(TEXT("$updated"), NowIso))
				{
					Err = TxDb.GetLastError();
					return false;
				}
				if (!StepStatementWithRetry(Upsert, Options.LockRetryCount, Options.LockRetryBaseDelayMs, InOutAttempts, bTxBusy, Err, TxDb))
				{
					return false;
				}
			}
			{
				FSQLitePreparedStatement Clear = TxDb.PrepareStatement(TEXT("DELETE FROM LoadoutSeals WHERE LoadoutId = $id;"));
				if (!Clear.IsValid() || !Clear.SetBindingValueByName(TEXT("$id"), Loadout.LoadoutId))
				{
					Err = TxDb.GetLastError();
					return false;
				}
				if (!StepStatementWithRetry(Clear, Options.LockRetryCount, Options.LockRetryBaseDelayMs, InOutAttempts, bTxBusy, Err, TxDb))
				{
					return false;
				}
			}
			for (const FHeroKillSealSlot& Slot : Loadout.Slots)
			{
				const int32 UnifiedIndex = EncodeUnifiedSlotIndex(Slot.Category, Slot.SlotIndex);
				FSQLitePreparedStatement InsertSlot = TxDb.PrepareStatement(
					TEXT("INSERT INTO LoadoutSeals (LoadoutId, SlotIndex, SlotCategory, CategorySlotIndex, SealId, Level) "
						"VALUES ($lid, $sidx, $cat, $cidx, $sid, $lvl);"));
				if (!InsertSlot.IsValid()
					|| !InsertSlot.SetBindingValueByName(TEXT("$lid"), Loadout.LoadoutId)
					|| !InsertSlot.SetBindingValueByName(TEXT("$sidx"), UnifiedIndex)
					|| !InsertSlot.SetBindingValueByName(TEXT("$cat"), static_cast<int32>(Slot.Category))
					|| !InsertSlot.SetBindingValueByName(TEXT("$cidx"), Slot.SlotIndex)
					|| !InsertSlot.SetBindingValueByName(TEXT("$sid"), Slot.SealId)
					|| !InsertSlot.SetBindingValueByName(TEXT("$lvl"), Slot.Level))
				{
					Err = TxDb.GetLastError();
					return false;
				}
				if (!StepStatementWithRetry(InsertSlot, Options.LockRetryCount, Options.LockRetryBaseDelayMs, InOutAttempts, bTxBusy, Err, TxDb))
				{
					return false;
				}
			}
			return true;
		});
	if (Result.bSuccess)
	{
		Result.Message = Result.BackupErrorMessage.IsEmpty()
			? TEXT("配装保存成功")
			: FString::Printf(TEXT("配装已保存至主库，但一致性备份更新失败：%s"), *Result.BackupErrorMessage);
	}
	return Result;
}

FHeroKillStorageResult FHeroKillStorageService::LoadLoadout(
	int64 LoadoutId,
	const FHeroKillGameDataSnapshot* OptionalSnapshot,
	FHeroKillSavedLoadout& OutLoadout,
	FHeroKillLoadoutValidationReport& OutValidation)
{
	OutLoadout = {};
	OutValidation = {};

	const FHeroKillStorageResult Result = HeroKillStorageInternal::RunReadWithConnection(
		IsOpen(), GetPaths(), GetOptions(),
		[&](FSQLiteDatabase& Db, FHeroKillStorageResult& ReadResult)
		{
			FSQLitePreparedStatement HeaderStmt = Db.PrepareStatement(
				TEXT("SELECT LoadoutId, Name, HeroId, ContentVersion FROM HeroLoadouts WHERE LoadoutId = $id;"));
			if (!HeaderStmt.IsValid() || !HeaderStmt.SetBindingValueByName(TEXT("$id"), LoadoutId))
			{
				ReadResult.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
				ReadResult.Message = Db.GetLastError();
				return;
			}

			bool bFound = false;
			const int64 HeaderRows = HeaderStmt.Execute([&](const FSQLitePreparedStatement& Stmt)
			{
				Stmt.GetColumnValueByIndex(0, OutLoadout.LoadoutId);
				Stmt.GetColumnValueByIndex(1, OutLoadout.Name);
				Stmt.GetColumnValueByIndex(2, OutLoadout.HeroId);
				Stmt.GetColumnValueByIndex(3, OutLoadout.ContentVersion);
				bFound = true;
				return ESQLitePreparedStatementExecuteRowResult::Stop;
			});
			if (HeaderRows == INDEX_NONE)
			{
				ReadResult.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
				ReadResult.Message = Db.GetLastError();
				return;
			}
			if (!bFound)
			{
				ReadResult.ErrorCode = EHeroKillStorageErrorCode::NotFound;
				ReadResult.Message = FString::Printf(TEXT("未找到编号为 %lld 的配装方案"), LoadoutId);
				return;
			}

			FSQLitePreparedStatement SlotStmt = Db.PrepareStatement(
				TEXT("SELECT SlotCategory, CategorySlotIndex, SealId, Level FROM LoadoutSeals WHERE LoadoutId = $id ORDER BY SlotIndex ASC;"));
			if (!SlotStmt.IsValid() || !SlotStmt.SetBindingValueByName(TEXT("$id"), LoadoutId))
			{
				ReadResult.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
				ReadResult.Message = Db.GetLastError();
				return;
			}
			const int64 SlotRows = SlotStmt.Execute([&](const FSQLitePreparedStatement& Stmt)
			{
				int32 CategoryInt = 0;
				FHeroKillSealSlot Slot;
				Stmt.GetColumnValueByIndex(0, CategoryInt);
				Stmt.GetColumnValueByIndex(1, Slot.SlotIndex);
				Stmt.GetColumnValueByIndex(2, Slot.SealId);
				Stmt.GetColumnValueByIndex(3, Slot.Level);
				Slot.Category = static_cast<EHeroKillSealCategory>(CategoryInt);
				OutLoadout.Slots.Add(MoveTemp(Slot));
				return ESQLitePreparedStatementExecuteRowResult::Continue;
			});
			if (SlotRows == INDEX_NONE)
			{
				ReadResult.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
				ReadResult.Message = Db.GetLastError();
				return;
			}

			ReadResult.bSuccess = true;
			ReadResult.Message = TEXT("读取配装成功");
		});

	if (Result.bSuccess && OptionalSnapshot != nullptr)
	{
		OutValidation = FHeroKillLoadoutValidator::ValidateAgainstSnapshot(OutLoadout, *OptionalSnapshot, true);
	}
	return Result;
}

FHeroKillStorageResult FHeroKillStorageService::ListLoadouts(TArray<FHeroKillSavedLoadout>& OutLoadouts)
{
	OutLoadouts.Reset();
	TArray<int64> Ids;
	const FHeroKillStorageResult IdResult = HeroKillStorageInternal::RunReadWithConnection(
		IsOpen(), GetPaths(), GetOptions(),
		[&](FSQLiteDatabase& Db, FHeroKillStorageResult& ReadResult)
		{
			const int64 QueryRes = Db.Execute(
				TEXT("SELECT LoadoutId FROM HeroLoadouts ORDER BY LoadoutId ASC;"),
				[&Ids](const FSQLitePreparedStatement& Stmt)
				{
					int64 Id = 0;
					if (Stmt.GetColumnValueByIndex(0, Id))
					{
						Ids.Add(Id);
					}
					return ESQLitePreparedStatementExecuteRowResult::Continue;
				});
			if (QueryRes == INDEX_NONE)
			{
				ReadResult.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
				ReadResult.Message = Db.GetLastError();
				return;
			}
			ReadResult.bSuccess = true;
		});
	if (!IdResult.bSuccess)
	{
		return IdResult;
	}

	for (int64 Id : Ids)
	{
		FHeroKillSavedLoadout Item;
		FHeroKillLoadoutValidationReport IgnoredValidation;
		const FHeroKillStorageResult LoadOne = LoadLoadout(Id, nullptr, Item, IgnoredValidation);
		if (!LoadOne.bSuccess)
		{
			return LoadOne;
		}
		OutLoadouts.Add(MoveTemp(Item));
	}
	return IdResult;
}

FHeroKillStorageResult FHeroKillStorageService::DeleteLoadout(int64 LoadoutId)
{
	const FHeroKillStorageOptions& Options = GetOptions();
	FHeroKillStorageResult Result = HeroKillStorageInternal::RunWriteTransactionWithConnection(
		IsOpen(), GetActiveSchemaVersion(), GetPaths(), Options, true,
		[&](FSQLiteDatabase& TxDb, int32& InOutAttempts, bool& bTxBusy, FString& Err) -> bool
		{
			bool bLegacyReadOnly = false;
			if (!HeroKillStorageInternal::IsLegacyV1ReadOnlyInTx(TxDb, bLegacyReadOnly, Err))
			{
				Err = Err.IsEmpty() ? TEXT("核验 V1 遗留只读状态失败") : Err;
				return false;
			}
			if (bLegacyReadOnly)
			{
				Err = TEXT("当前数据库含 V1 迁移遗留历史配装或牌组，已设为只读追溯，拒绝删除");
				return false;
			}

			FSQLitePreparedStatement DelStmt = TxDb.PrepareStatement(
				TEXT("DELETE FROM HeroLoadouts WHERE LoadoutId = $id;"));
			if (!DelStmt.IsValid() || !DelStmt.SetBindingValueByName(TEXT("$id"), LoadoutId))
			{
				Err = TxDb.GetLastError();
				return false;
			}
			return HeroKillStorageInternal::StepStatementWithRetry(
				DelStmt, Options.LockRetryCount, Options.LockRetryBaseDelayMs, InOutAttempts, bTxBusy, Err, TxDb);
		});
	if (Result.bSuccess)
	{
		Result.Message = Result.BackupErrorMessage.IsEmpty()
			? TEXT("配装删除成功")
			: FString::Printf(TEXT("配装已从主库删除，但一致性备份更新失败：%s"), *Result.BackupErrorMessage);
	}
	return Result;
}
