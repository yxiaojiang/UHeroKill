// 版权与工程归属：HeroKill
// 职责：实现 V2 养成经济、唯一印实例装卸（防一印多装）、商店直购、B30 调试台与 BattleId 单事务幂等终局结算。
// 依赖：HeroKillProgressionService.h、HeroKillStorageInternal.h 与 HeroKillLoadoutValidator.h。
// 生命周期边界：独立编译单元，不持有持久连接；每个业务操作复用共用读写入口并遵循原子提交/回滚与主备分离契约。

#include "Storage/HeroKillProgressionService.h"

#include "Storage/HeroKillLoadoutValidator.h"
#include "Storage/HeroKillStorageInternal.h"

namespace HeroKillStorageInternal
{
	bool QueryWalletInTx(FSQLiteDatabase& Db, FHeroKillWalletState& OutWallet, FString& OutError)
	{
		OutWallet = {};
		int32 StarterInt = 0;
		bool bFound = false;
		FSQLitePreparedStatement Stmt = Db.PrepareStatement(
			TEXT("SELECT Gold, Ingot, StarterGrantApplied FROM PlayerProfiles WHERE ProfileId = 'default' LIMIT 1;"));
		if (!Stmt.IsValid())
		{
			OutError = Db.GetLastError();
			return false;
		}
		const int64 Res = Stmt.Execute([&](const FSQLitePreparedStatement& Row)
		{
			Row.GetColumnValueByIndex(0, OutWallet.Gold);
			Row.GetColumnValueByIndex(1, OutWallet.Ingot);
			Row.GetColumnValueByIndex(2, StarterInt);
			bFound = true;
			return ESQLitePreparedStatementExecuteRowResult::Stop;
		});
		if (Res == INDEX_NONE || !bFound)
		{
			OutError = bFound ? Db.GetLastError() : TEXT("未找到默认玩家档案 default");
			return false;
		}
		OutWallet.bStarterGrantApplied = (StarterInt != 0);
		return true;
	}

	bool QueryHeroInTx(FSQLiteDatabase& Db, const FString& HeroId, FHeroKillHeroRosterEntry& OutEntry, bool& OutFound, FString& OutError)
	{
		OutFound = false;
		OutEntry = {};
		FSQLitePreparedStatement Stmt = Db.PrepareStatement(
			TEXT("SELECT HeroId, Star, Level, Shards, Unlocked FROM HeroRoster WHERE HeroId = $id LIMIT 1;"));
		if (!Stmt.IsValid() || !Stmt.SetBindingValueByName(TEXT("$id"), HeroId))
		{
			OutError = Db.GetLastError();
			return false;
		}
		const int64 Res = Stmt.Execute([&](const FSQLitePreparedStatement& Row)
		{
			int32 UnlockedInt = 1;
			Row.GetColumnValueByIndex(0, OutEntry.HeroId);
			Row.GetColumnValueByIndex(1, OutEntry.Star);
			Row.GetColumnValueByIndex(2, OutEntry.Level);
			Row.GetColumnValueByIndex(3, OutEntry.Shards);
			Row.GetColumnValueByIndex(4, UnlockedInt);
			OutEntry.bUnlocked = (UnlockedInt != 0);
			OutFound = true;
			return ESQLitePreparedStatementExecuteRowResult::Stop;
		});
		if (Res == INDEX_NONE)
		{
			OutError = Db.GetLastError();
			return false;
		}
		return true;
	}

	bool QuerySealInTx(FSQLiteDatabase& Db, int64 InstanceId, FHeroKillSealInstanceRecord& OutSeal, bool& OutFound, FString& OutError)
	{
		OutFound = false;
		OutSeal = {};
		FSQLitePreparedStatement Stmt = Db.PrepareStatement(
			TEXT("SELECT SealInstanceId, SealId, Category, Star, Level, ObtainedSource FROM SealInventory WHERE SealInstanceId = $id LIMIT 1;"));
		if (!Stmt.IsValid() || !Stmt.SetBindingValueByName(TEXT("$id"), InstanceId))
		{
			OutError = Db.GetLastError();
			return false;
		}
		const int64 Res = Stmt.Execute([&](const FSQLitePreparedStatement& Row)
		{
			int32 CatInt = 0;
			Row.GetColumnValueByIndex(0, OutSeal.SealInstanceId);
			Row.GetColumnValueByIndex(1, OutSeal.SealId);
			Row.GetColumnValueByIndex(2, CatInt);
			Row.GetColumnValueByIndex(3, OutSeal.Star);
			Row.GetColumnValueByIndex(4, OutSeal.Level);
			Row.GetColumnValueByIndex(5, OutSeal.ObtainedSource);
			OutSeal.Category = (CatInt == 0) ? EHeroKillSealCategory::Main : EHeroKillSealCategory::Support;
			OutFound = true;
			return ESQLitePreparedStatementExecuteRowResult::Stop;
		});
		if (Res == INDEX_NONE)
		{
			OutError = Db.GetLastError();
			return false;
		}
		return true;
	}

	bool SpendCurrencyInTx(
		FSQLiteDatabase& Db,
		EHeroKillCurrencyType Currency,
		int64 Amount,
		int32& InOutAttempts,
		bool& OutBusy,
		FString& OutError)
	{
		if (Amount <= 0)
		{
			return true;
		}
		FHeroKillWalletState Wallet;
		if (!QueryWalletInTx(Db, Wallet, OutError))
		{
			return false;
		}
		const int64 Current = (Currency == EHeroKillCurrencyType::Gold) ? Wallet.Gold : Wallet.Ingot;
		if (Current < Amount)
		{
			OutError = FString::Printf(
				TEXT("%s不足：需要 %lld，当前 %lld"),
				Currency == EHeroKillCurrencyType::Gold ? TEXT("金币") : TEXT("元宝"),
				Amount, Current);
			return false;
		}
		const TCHAR* Sql = (Currency == EHeroKillCurrencyType::Gold)
			? TEXT("UPDATE PlayerProfiles SET Gold = Gold - $amt, UpdatedAt = $ts WHERE ProfileId = 'default' AND Gold >= $amt;")
			: TEXT("UPDATE PlayerProfiles SET Ingot = Ingot - $amt, UpdatedAt = $ts WHERE ProfileId = 'default' AND Ingot >= $amt;");
		FSQLitePreparedStatement Stmt = Db.PrepareStatement(Sql);
		int64 Changes = 0;
		if (!Stmt.IsValid()
			|| !Stmt.SetBindingValueByName(TEXT("$amt"), Amount)
			|| !Stmt.SetBindingValueByName(TEXT("$ts"), MakeUtcIsoTimestamp())
			|| !StepStatementWithRetry(Stmt, 2, 10, InOutAttempts, OutBusy, OutError, Db)
			|| !QueryLastChangeCountInTx(Db, Changes, OutError)
			|| Changes != 1)
		{
			OutError = OutError.IsEmpty() ? TEXT("扣款未更新预期玩家档案行") : OutError;
			return false;
		}
		return true;
	}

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
		const FHeroKillGameDataSnapshot* Snapshot,
		const FHeroKillProgressionConfig* Config)
	{
		if (Category != EHeroKillSealCategory::Main && Category != EHeroKillSealCategory::Support)
		{
			OutError = TEXT("印实例类别枚举非法");
			return false;
		}
		if (Star < 1 || Star > 5 || Level < 1 || Level > 50 || (Category == EHeroKillSealCategory::Main && Level != 1) || SealId.IsEmpty())
		{
			OutError = FString::Printf(TEXT("印实例参数非法（SealId=%s, Star=%d, Level=%d）"), *SealId, Star, Level);
			return false;
		}
		// S27-R1-03：快照分支必须拒绝缺失、禁用、原生专属或星级不一致；无快照仅接受已经静态定义校验过的隔离配表。
		if (Snapshot != nullptr)
		{
			if (Category == EHeroKillSealCategory::Main)
			{
				const FHeroKillMainSealDefinition* Def = Snapshot->MainSealsById.Find(SealId);
				if (Def == nullptr || !Def->bEnabled || Def->bInnateExclusive || Def->Star < 1 || Def->Star > 5 || Def->Star != Star)
				{
					OutError = FString::Printf(TEXT("主印 %s 不存在、已禁用、为原生专属或星级与定义不符"), *SealId);
					return false;
				}
			}
			else
			{
				const FHeroKillSupportSealDefinition* Def = Snapshot->SupportSealsById.Find(SealId);
				if (Def == nullptr || !Def->bEnabled || Def->Star < 1 || Def->Star > 5 || Def->Star != Star)
				{
					OutError = FString::Printf(TEXT("辅印 %s 不存在、已禁用或星级与定义不符"), *SealId);
					return false;
				}
			}
		}
		else if (Config != nullptr && Config->bSealDefinitionsVerified)
		{
			const FHeroKillShopPriceEntry* ShopEntry = Config->ShopPricesByItemId.Find(SealId);
			const FHeroKillPreFixedSealDrop* DropEntry = Config->DropSealCatalogById.Find(SealId);
			const FString ExpectedType = (Category == EHeroKillSealCategory::Main) ? TEXT("MainSeal") : TEXT("SupportSeal");
			const bool bMatchesShop = (ShopEntry != nullptr && ShopEntry->ItemType == ExpectedType && ShopEntry->Star == Star);
			const bool bMatchesDrop = (DropEntry != nullptr && DropEntry->Category == Category && DropEntry->Star == Star);
			if (!bMatchesShop && !bMatchesDrop)
			{
				OutError = FString::Printf(TEXT("未绑定快照且已校验配表中找不到合法印定义 %s"), *SealId);
				return false;
			}
		}
		else
		{
			OutError = TEXT("缺少静态快照或经静态定义校验的隔离配表，拒绝写入未验证印实例");
			return false;
		}
		FSQLitePreparedStatement Stmt = Db.PrepareStatement(
			TEXT("INSERT INTO SealInventory (SealId, Category, Star, Level, ObtainedSource, ObtainedAt) VALUES ($sid, $cat, $star, $lv, $src, $ts);"));
		int64 Changes = 0;
		if (!Stmt.IsValid()
			|| !Stmt.SetBindingValueByName(TEXT("$sid"), SealId)
			|| !Stmt.SetBindingValueByName(TEXT("$cat"), static_cast<int32>(Category))
			|| !Stmt.SetBindingValueByName(TEXT("$star"), Star)
			|| !Stmt.SetBindingValueByName(TEXT("$lv"), Level)
			|| !Stmt.SetBindingValueByName(TEXT("$src"), Source)
			|| !Stmt.SetBindingValueByName(TEXT("$ts"), MakeUtcIsoTimestamp())
			|| !StepStatementWithRetry(Stmt, 2, 10, InOutAttempts, OutBusy, OutError, Db)
			|| !QueryLastChangeCountInTx(Db, Changes, OutError)
			|| Changes != 1)
		{
			OutError = OutError.IsEmpty() ? TEXT("写入印实例失败") : OutError;
			return false;
		}
		OutInstanceId = 0;
		FSQLitePreparedStatement RowIdStmt = Db.PrepareStatement(TEXT("SELECT last_insert_rowid();"));
		if (!RowIdStmt.IsValid() || RowIdStmt.Execute([&OutInstanceId](const FSQLitePreparedStatement& Row)
		{
			Row.GetColumnValueByIndex(0, OutInstanceId);
			return ESQLitePreparedStatementExecuteRowResult::Stop;
		}) == INDEX_NONE || OutInstanceId <= 0)
		{
			OutError = Db.GetLastError().IsEmpty() ? TEXT("读取新印实例 ID 失败") : Db.GetLastError();
			return false;
		}
		return true;
	}
}

FHeroKillProgressionService::FHeroKillProgressionService(
	FHeroKillStorageService& InStorage,
	const FHeroKillProgressionConfig& InConfig,
	const FHeroKillGameDataSnapshot* InSnapshot)
	: Storage(InStorage)
	, Config(InConfig)
	, StaticSnapshot(InSnapshot)
{
}

void FHeroKillProgressionService::SetStaticSnapshot(const FHeroKillGameDataSnapshot* InSnapshot)
{
	StaticSnapshot = InSnapshot;
}

FHeroKillStorageResult FHeroKillProgressionService::GetWallet(FHeroKillWalletState& OutWallet) const
{
	return HeroKillStorageInternal::RunReadWithConnection(
		Storage.IsOpen(), Storage.GetPaths(), Storage.GetOptions(),
		[&OutWallet](FSQLiteDatabase& Db, FHeroKillStorageResult& Result)
		{
			FString Err;
			if (!HeroKillStorageInternal::QueryWalletInTx(Db, OutWallet, Err))
			{
				Result.bSuccess = false;
				Result.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
				Result.Message = Err;
				return;
			}
			Result.bSuccess = true;
		});
}

FHeroKillStorageResult FHeroKillProgressionService::GetHeroRosterEntry(const FString& HeroId, FHeroKillHeroRosterEntry& OutEntry) const
{
	return HeroKillStorageInternal::RunReadWithConnection(
		Storage.IsOpen(), Storage.GetPaths(), Storage.GetOptions(),
		[&HeroId, &OutEntry](FSQLiteDatabase& Db, FHeroKillStorageResult& Result)
		{
			bool bFound = false;
			FString Err;
			if (!HeroKillStorageInternal::QueryHeroInTx(Db, HeroId, OutEntry, bFound, Err))
			{
				Result.bSuccess = false;
				Result.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
				Result.Message = Err;
				return;
			}
			if (!bFound)
			{
				Result.bSuccess = false;
				Result.ErrorCode = EHeroKillStorageErrorCode::NotFound;
				Result.Message = FString::Printf(TEXT("未找到武将档案 %s"), *HeroId);
				return;
			}
			Result.bSuccess = true;
		});
}

FHeroKillStorageResult FHeroKillProgressionService::UpsertHeroRosterEntry(const FHeroKillHeroRosterEntry& Entry)
{
	return HeroKillStorageInternal::RunWriteTransactionWithConnection(
		Storage.IsOpen(), Storage.GetActiveSchemaVersion(), Storage.GetPaths(), Storage.GetOptions(),
		Storage.GetOptions().bAutoBackupOnWrite,
		[&Entry](FSQLiteDatabase& TxDb, int32& Attempts, bool& bBusy, FString& TxErr) -> bool
		{
			if (Entry.HeroId.IsEmpty() || Entry.Star < 1 || Entry.Star > 5 || Entry.Level < 1 || Entry.Level > 50)
			{
				TxErr = TEXT("武将档案参数非法（星级 1..5，等级 1..50）");
				return false;
			}
			FSQLitePreparedStatement Stmt = TxDb.PrepareStatement(
				TEXT("INSERT INTO HeroRoster (HeroId, Star, Level, Shards, Unlocked, UpdatedAt) VALUES ($id, $star, $lv, $shards, $unl, $ts) ")
				TEXT("ON CONFLICT(HeroId) DO UPDATE SET Star=excluded.Star, Level=excluded.Level, Shards=excluded.Shards, Unlocked=excluded.Unlocked, UpdatedAt=excluded.UpdatedAt;"));
			if (!Stmt.IsValid()
				|| !Stmt.SetBindingValueByName(TEXT("$id"), Entry.HeroId)
				|| !Stmt.SetBindingValueByName(TEXT("$star"), Entry.Star)
				|| !Stmt.SetBindingValueByName(TEXT("$lv"), Entry.Level)
				|| !Stmt.SetBindingValueByName(TEXT("$shards"), Entry.Shards)
				|| !Stmt.SetBindingValueByName(TEXT("$unl"), Entry.bUnlocked ? 1 : 0)
				|| !Stmt.SetBindingValueByName(TEXT("$ts"), HeroKillStorageInternal::MakeUtcIsoTimestamp())
				|| !HeroKillStorageInternal::StepStatementWithRetry(Stmt, 2, 10, Attempts, bBusy, TxErr, TxDb))
			{
				TxErr = TxErr.IsEmpty() ? TxDb.GetLastError() : TxErr;
				return false;
			}
			return true;
		});
}

FHeroKillStorageResult FHeroKillProgressionService::GetMaterialQuantity(const FString& MaterialId, int64& OutQuantity) const
{
	OutQuantity = 0;
	return HeroKillStorageInternal::RunReadWithConnection(
		Storage.IsOpen(), Storage.GetPaths(), Storage.GetOptions(),
		[&MaterialId, &OutQuantity](FSQLiteDatabase& Db, FHeroKillStorageResult& Result)
		{
			FSQLitePreparedStatement Stmt = Db.PrepareStatement(
				TEXT("SELECT Quantity FROM MaterialInventory WHERE MaterialId = $id LIMIT 1;"));
			if (!Stmt.IsValid() || !Stmt.SetBindingValueByName(TEXT("$id"), MaterialId))
			{
				Result.bSuccess = false;
				Result.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
				Result.Message = Db.GetLastError();
				return;
			}
			const int64 QRes = Stmt.Execute([&OutQuantity](const FSQLitePreparedStatement& Row)
			{
				Row.GetColumnValueByIndex(0, OutQuantity);
				return ESQLitePreparedStatementExecuteRowResult::Stop;
			});
			if (QRes == INDEX_NONE)
			{
				Result.bSuccess = false;
				Result.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
				Result.Message = Db.GetLastError();
				return;
			}
			Result.bSuccess = true;
		});
}

FHeroKillStorageResult FHeroKillProgressionService::ListSealInventory(TArray<FHeroKillSealInstanceRecord>& OutSeals) const
{
	OutSeals.Reset();
	return HeroKillStorageInternal::RunReadWithConnection(
		Storage.IsOpen(), Storage.GetPaths(), Storage.GetOptions(),
		[&OutSeals](FSQLiteDatabase& Db, FHeroKillStorageResult& Result)
		{
			const int64 Res = Db.Execute(
				TEXT("SELECT SealInstanceId, SealId, Category, Star, Level, ObtainedSource FROM SealInventory ORDER BY SealInstanceId ASC;"),
				[&OutSeals](const FSQLitePreparedStatement& Row)
				{
					FHeroKillSealInstanceRecord Rec;
					int32 CatInt = 0;
					Row.GetColumnValueByIndex(0, Rec.SealInstanceId);
					Row.GetColumnValueByIndex(1, Rec.SealId);
					Row.GetColumnValueByIndex(2, CatInt);
					Row.GetColumnValueByIndex(3, Rec.Star);
					Row.GetColumnValueByIndex(4, Rec.Level);
					Row.GetColumnValueByIndex(5, Rec.ObtainedSource);
					Rec.Category = (CatInt == 0) ? EHeroKillSealCategory::Main : EHeroKillSealCategory::Support;
					OutSeals.Add(MoveTemp(Rec));
					return ESQLitePreparedStatementExecuteRowResult::Continue;
				});
			if (Res == INDEX_NONE)
			{
				Result.bSuccess = false;
				Result.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
				Result.Message = Db.GetLastError();
				return;
			}
			Result.bSuccess = true;
		});
}

FHeroKillStorageResult FHeroKillProgressionService::GetHeroEquippedSlots(
	const FString& HeroId,
	TArray<FHeroKillSealSlot>& OutSlots,
	TArray<int64>& OutInstanceIds) const
{
	OutSlots.Reset();
	OutInstanceIds.Reset();
	return HeroKillStorageInternal::RunReadWithConnection(
		Storage.IsOpen(), Storage.GetPaths(), Storage.GetOptions(),
		[&HeroId, &OutSlots, &OutInstanceIds](FSQLiteDatabase& Db, FHeroKillStorageResult& Result)
		{
			FSQLitePreparedStatement Stmt = Db.PrepareStatement(
				TEXT("SELECT e.SlotCategory, e.SlotIndex, e.SealInstanceId, s.SealId, s.Level ")
				TEXT("FROM HeroEquippedSeals e JOIN SealInventory s ON e.SealInstanceId = s.SealInstanceId ")
				TEXT("WHERE e.HeroId = $hid ORDER BY e.SlotCategory ASC, e.SlotIndex ASC;"));
			if (!Stmt.IsValid() || !Stmt.SetBindingValueByName(TEXT("$hid"), HeroId))
			{
				Result.bSuccess = false;
				Result.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
				Result.Message = Db.GetLastError();
				return;
			}
			const int64 Res = Stmt.Execute([&](const FSQLitePreparedStatement& Row)
			{
				int32 CatInt = 0;
				int64 InstId = 0;
				FHeroKillSealSlot Slot;
				Row.GetColumnValueByIndex(0, CatInt);
				Row.GetColumnValueByIndex(1, Slot.SlotIndex);
				Row.GetColumnValueByIndex(2, InstId);
				Row.GetColumnValueByIndex(3, Slot.SealId);
				Row.GetColumnValueByIndex(4, Slot.Level);
				Slot.Category = (CatInt == 0) ? EHeroKillSealCategory::Main : EHeroKillSealCategory::Support;
				OutSlots.Add(MoveTemp(Slot));
				OutInstanceIds.Add(InstId);
				return ESQLitePreparedStatementExecuteRowResult::Continue;
			});
			if (Res == INDEX_NONE)
			{
				Result.bSuccess = false;
				Result.ErrorCode = EHeroKillStorageErrorCode::SqlExecutionFailed;
				Result.Message = Db.GetLastError();
				return;
			}
			Result.bSuccess = true;
		});
}

FHeroKillStorageResult FHeroKillProgressionService::UpgradeHeroLevel(const FString& HeroId)
{
	return HeroKillStorageInternal::RunWriteTransactionWithConnection(
		Storage.IsOpen(), Storage.GetActiveSchemaVersion(), Storage.GetPaths(), Storage.GetOptions(),
		Storage.GetOptions().bAutoBackupOnWrite,
		[this, &HeroId](FSQLiteDatabase& TxDb, int32& Attempts, bool& bBusy, FString& TxErr) -> bool
		{
			FHeroKillHeroRosterEntry Hero;
			bool bFound = false;
			if (!HeroKillStorageInternal::QueryHeroInTx(TxDb, HeroId, Hero, bFound, TxErr)) return false;
			if (!bFound) { TxErr = TEXT("未找到指定武将"); return false; }
			if (Hero.Level >= 50) { TxErr = TEXT("武将已满级（50级）"); return false; }
			const int32 NextLevel = Hero.Level + 1;
			const FHeroKillCurrencyCost* Cost = Config.HeroLevelUpCosts.Find(NextLevel);
			if (Cost == nullptr) { TxErr = FString::Printf(TEXT("缺少等级 %d 升级费用配置"), NextLevel); return false; }
			if (!HeroKillStorageInternal::SpendCurrencyInTx(TxDb, Cost->Currency, Cost->Amount, Attempts, bBusy, TxErr)) return false;

			FSQLitePreparedStatement Stmt = TxDb.PrepareStatement(
				TEXT("UPDATE HeroRoster SET Level = $lv, UpdatedAt = $ts WHERE HeroId = $id;"));
			int64 Changes = 0;
			if (!Stmt.IsValid()
				|| !Stmt.SetBindingValueByName(TEXT("$lv"), NextLevel)
				|| !Stmt.SetBindingValueByName(TEXT("$ts"), HeroKillStorageInternal::MakeUtcIsoTimestamp())
				|| !Stmt.SetBindingValueByName(TEXT("$id"), HeroId)
				|| !HeroKillStorageInternal::StepStatementWithRetry(Stmt, 2, 10, Attempts, bBusy, TxErr, TxDb)
				|| !HeroKillStorageInternal::QueryLastChangeCountInTx(TxDb, Changes, TxErr)
				|| Changes != 1)
			{
				TxErr = TxErr.IsEmpty() ? TEXT("更新武将等级未命中预期行") : TxErr;
				return false;
			}
			return true;
		});
}

FHeroKillStorageResult FHeroKillProgressionService::UpgradeHeroStar(const FString& HeroId, const FString& Faction)
{
	return HeroKillStorageInternal::RunWriteTransactionWithConnection(
		Storage.IsOpen(), Storage.GetActiveSchemaVersion(), Storage.GetPaths(), Storage.GetOptions(),
		Storage.GetOptions().bAutoBackupOnWrite,
		[this, &HeroId, &Faction](FSQLiteDatabase& TxDb, int32& Attempts, bool& bBusy, FString& TxErr) -> bool
		{
			// S27-R1-03：升星必须以绑定的英雄静态定义阵营为唯一权威来源，绝不信任调用方任意传入的合法阵营文本。
			if (StaticSnapshot == nullptr)
			{
				TxErr = TEXT("升星需要绑定静态数据快照以核验英雄权威阵营");
				return false;
			}
			const FHeroKillHeroDefinition* HeroDef = StaticSnapshot->HeroesById.Find(HeroId);
			if (HeroDef == nullptr || !HeroDef->bEnabled)
			{
				TxErr = FString::Printf(TEXT("静态快照中找不到已启用的英雄 %s"), *HeroId);
				return false;
			}
			const FString& AuthoritativeFaction = HeroDef->Faction;
			if (AuthoritativeFaction != TEXT("君") && AuthoritativeFaction != TEXT("臣") && AuthoritativeFaction != TEXT("民"))
			{
				TxErr = FString::Printf(TEXT("英雄 %s 静态阵营缺失或非法：%s"), *HeroId, *AuthoritativeFaction);
				return false;
			}
			if (!Faction.IsEmpty() && Faction != AuthoritativeFaction)
			{
				TxErr = FString::Printf(TEXT("请求阵营 %s 与英雄 %s 真实静态阵营 %s 不一致"), *Faction, *HeroId, *AuthoritativeFaction);
				return false;
			}

			FHeroKillHeroRosterEntry Hero;
			bool bFound = false;
			if (!HeroKillStorageInternal::QueryHeroInTx(TxDb, HeroId, Hero, bFound, TxErr)) return false;
			if (!bFound) { TxErr = TEXT("未找到指定武将"); return false; }
			if (!Hero.bUnlocked) { TxErr = TEXT("武将尚未解锁"); return false; }
			if (Hero.Star >= 5) { TxErr = TEXT("武将已满星（5星）"); return false; }
			const FHeroKillHeroStarUpRule* Rule = Config.HeroStarUpRules.FindByPredicate([&](const FHeroKillHeroStarUpRule& R)
			{
				return R.FromStar == Hero.Star && R.ToStar == Hero.Star + 1 && R.Faction == AuthoritativeFaction;
			});
			if (Rule == nullptr) { TxErr = TEXT("未找到与英雄权威阵营匹配的升星配方规则"); return false; }

			// 校验对应英雄元神（B23/B440：20/50/120/250）
			if (Hero.Shards < Rule->RequiredHeroShards)
			{
				TxErr = FString::Printf(TEXT("武将 %s 元神不足：需要 %lld，当前 %lld"), *HeroId, Rule->RequiredHeroShards, Hero.Shards);
				return false;
			}

			// 校验全部所需材料（先按 MaterialId 合计，并校验材料属于权威阵营，防止错阵营或重复条目漏洞）
			if (Rule->RequiredMaterials.IsEmpty())
			{
				TxErr = TEXT("升星配方缺少材料需求");
				return false;
			}
			TMap<FString, int64> AggregatedMaterials;
			for (const FHeroKillMaterialCost& MatCost : Rule->RequiredMaterials)
			{
				const FHeroKillMaterialDefinition* MatDef = Config.MaterialsById.Find(MatCost.MaterialId);
				if (MatCost.MaterialId.IsEmpty() || MatCost.Count <= 0 || MatDef == nullptr || MatDef->Faction != AuthoritativeFaction)
				{
					TxErr = FString::Printf(TEXT("升星配方包含非法、未知或跨阵营材料项：%s"), *MatCost.MaterialId);
					return false;
				}
				AggregatedMaterials.FindOrAdd(MatCost.MaterialId) += MatCost.Count;
			}
			for (const TPair<FString, int64>& MatPair : AggregatedMaterials)
			{
				int64 OwnedMat = 0;
				FSQLitePreparedStatement MatQ = TxDb.PrepareStatement(TEXT("SELECT Quantity FROM MaterialInventory WHERE MaterialId = $m LIMIT 1;"));
				if (!MatQ.IsValid() || !MatQ.SetBindingValueByName(TEXT("$m"), MatPair.Key))
				{
					TxErr = TxDb.GetLastError();
					return false;
				}
				const int64 QRes = MatQ.Execute([&OwnedMat](const FSQLitePreparedStatement& Row)
				{
					Row.GetColumnValueByIndex(0, OwnedMat);
					return ESQLitePreparedStatementExecuteRowResult::Stop;
				});
				if (QRes == INDEX_NONE)
				{
					TxErr = TxDb.GetLastError();
					return false;
				}
				if (OwnedMat < MatPair.Value)
				{
					TxErr = FString::Printf(TEXT("升星材料 %s 不足：需要 %lld，当前 %lld"), *MatPair.Key, MatPair.Value, OwnedMat);
					return false;
				}
			}

			if (!HeroKillStorageInternal::SpendCurrencyInTx(TxDb, EHeroKillCurrencyType::Gold, Rule->GoldCost, Attempts, bBusy, TxErr)) return false;

			// 原子扣除合计后的全部材料并核对影响行数
			for (const TPair<FString, int64>& MatPair : AggregatedMaterials)
			{
				FSQLitePreparedStatement MatU = TxDb.PrepareStatement(TEXT("UPDATE MaterialInventory SET Quantity = Quantity - $c, UpdatedAt = $ts WHERE MaterialId = $m AND Quantity >= $c;"));
				int64 MatChanges = 0;
				if (!MatU.IsValid() || !MatU.SetBindingValueByName(TEXT("$c"), MatPair.Value) || !MatU.SetBindingValueByName(TEXT("$ts"), HeroKillStorageInternal::MakeUtcIsoTimestamp()) || !MatU.SetBindingValueByName(TEXT("$m"), MatPair.Key)
					|| !HeroKillStorageInternal::StepStatementWithRetry(MatU, 2, 10, Attempts, bBusy, TxErr, TxDb)
					|| !HeroKillStorageInternal::QueryLastChangeCountInTx(TxDb, MatChanges, TxErr)
					|| MatChanges != 1)
				{
					TxErr = TxErr.IsEmpty() ? FString::Printf(TEXT("扣除升星材料 %s 未命中预期行"), *MatPair.Key) : TxErr;
					return false;
				}
			}

			// 原子扣除对应英雄元神并升星，核对实际影响行数
			FSQLitePreparedStatement HeroU = TxDb.PrepareStatement(TEXT("UPDATE HeroRoster SET Star = $st, Shards = Shards - $sh, UpdatedAt = $ts WHERE HeroId = $id AND Shards >= $sh;"));
			int64 HeroChanges = 0;
			if (!HeroU.IsValid() || !HeroU.SetBindingValueByName(TEXT("$st"), Hero.Star + 1) || !HeroU.SetBindingValueByName(TEXT("$sh"), Rule->RequiredHeroShards)
				|| !HeroU.SetBindingValueByName(TEXT("$ts"), HeroKillStorageInternal::MakeUtcIsoTimestamp()) || !HeroU.SetBindingValueByName(TEXT("$id"), HeroId)
				|| !HeroKillStorageInternal::StepStatementWithRetry(HeroU, 2, 10, Attempts, bBusy, TxErr, TxDb)
				|| !HeroKillStorageInternal::QueryLastChangeCountInTx(TxDb, HeroChanges, TxErr)
				|| HeroChanges != 1)
			{
				TxErr = TxErr.IsEmpty() ? TEXT("升星扣元神未命中预期武将行") : TxErr;
				return false;
			}
			return true;
		});
}

FHeroKillStorageResult FHeroKillProgressionService::UpgradeSupportSealLevel(int64 SealInstanceId)
{
	return HeroKillStorageInternal::RunWriteTransactionWithConnection(
		Storage.IsOpen(), Storage.GetActiveSchemaVersion(), Storage.GetPaths(), Storage.GetOptions(),
		Storage.GetOptions().bAutoBackupOnWrite,
		[this, SealInstanceId](FSQLiteDatabase& TxDb, int32& Attempts, bool& bBusy, FString& TxErr) -> bool
		{
			FHeroKillSealInstanceRecord Seal;
			bool bFound = false;
			if (!HeroKillStorageInternal::QuerySealInTx(TxDb, SealInstanceId, Seal, bFound, TxErr)) return false;
			if (!bFound) { TxErr = TEXT("未找到指定印实例"); return false; }
			if (Seal.Category != EHeroKillSealCategory::Support) { TxErr = TEXT("主印为固定星级无等级，不可升级"); return false; }
			if (StaticSnapshot != nullptr)
			{
				const FHeroKillSupportSealDefinition* Def = StaticSnapshot->SupportSealsById.Find(Seal.SealId);
				if (Def == nullptr || !Def->bEnabled) { TxErr = TEXT("辅印定义不存在或已禁用"); return false; }
			}
			if (Seal.Level >= 50) { TxErr = TEXT("辅印已满级（50级）"); return false; }
			const int32 NextLevel = Seal.Level + 1;

			// 若已装备在武将身上，不得升过持有者等级；查询失败严格回滚，禁止回退默认值 50。
			int32 OwnerHeroLevel = 50;
			FSQLitePreparedStatement OwnerQ = TxDb.PrepareStatement(
				TEXT("SELECT r.Level FROM HeroEquippedSeals e JOIN HeroRoster r ON e.HeroId = r.HeroId WHERE e.SealInstanceId = $sid LIMIT 1;"));
			if (!OwnerQ.IsValid() || !OwnerQ.SetBindingValueByName(TEXT("$sid"), SealInstanceId))
			{
				TxErr = TxDb.GetLastError();
				return false;
			}
			const int64 OwnerRes = OwnerQ.Execute([&OwnerHeroLevel](const FSQLitePreparedStatement& Row)
			{
				Row.GetColumnValueByIndex(0, OwnerHeroLevel);
				return ESQLitePreparedStatementExecuteRowResult::Stop;
			});
			if (OwnerRes == INDEX_NONE)
			{
				TxErr = TxDb.GetLastError();
				return false;
			}
			if (NextLevel > OwnerHeroLevel)
			{
				TxErr = FString::Printf(TEXT("辅印等级 %d 不得超过持有者等级 %d"), NextLevel, OwnerHeroLevel);
				return false;
			}
			const FHeroKillCurrencyCost* Cost = Config.SupportLevelUpCosts.Find(NextLevel);
			if (Cost == nullptr) { TxErr = FString::Printf(TEXT("缺少辅印等级 %d 费用配置"), NextLevel); return false; }
			if (!HeroKillStorageInternal::SpendCurrencyInTx(TxDb, Cost->Currency, Cost->Amount, Attempts, bBusy, TxErr)) return false;

			FSQLitePreparedStatement Upd = TxDb.PrepareStatement(TEXT("UPDATE SealInventory SET Level = $lv WHERE SealInstanceId = $sid;"));
			int64 UpdChanges = 0;
			if (!Upd.IsValid() || !Upd.SetBindingValueByName(TEXT("$lv"), NextLevel) || !Upd.SetBindingValueByName(TEXT("$sid"), SealInstanceId)
				|| !HeroKillStorageInternal::StepStatementWithRetry(Upd, 2, 10, Attempts, bBusy, TxErr, TxDb)
				|| !HeroKillStorageInternal::QueryLastChangeCountInTx(TxDb, UpdChanges, TxErr)
				|| UpdChanges != 1)
			{
				TxErr = TxErr.IsEmpty() ? TEXT("更新辅印等级未命中预期行") : TxErr;
				return false;
			}
			return true;
		});
}

FHeroKillStorageResult FHeroKillProgressionService::EquipSealToHero(
	const FString& HeroId,
	EHeroKillSealCategory Category,
	int32 SlotIndex,
	int64 SealInstanceId,
	const FHeroKillGameDataSnapshot& Snapshot,
	bool bFreeDebugReplace)
{
	return HeroKillStorageInternal::RunWriteTransactionWithConnection(
		Storage.IsOpen(), Storage.GetActiveSchemaVersion(), Storage.GetPaths(), Storage.GetOptions(),
		Storage.GetOptions().bAutoBackupOnWrite,
		[this, &HeroId, Category, SlotIndex, SealInstanceId, &Snapshot, bFreeDebugReplace](FSQLiteDatabase& TxDb, int32& Attempts, bool& bBusy, FString& TxErr) -> bool
		{
			FHeroKillHeroRosterEntry Hero;
			bool bHeroFound = false;
			if (!HeroKillStorageInternal::QueryHeroInTx(TxDb, HeroId, Hero, bHeroFound, TxErr)) return false;
			if (!bHeroFound) { TxErr = TEXT("未找到指定武将"); return false; }

			FHeroKillSealInstanceRecord Seal;
			bool bSealFound = false;
			if (!HeroKillStorageInternal::QuerySealInTx(TxDb, SealInstanceId, Seal, bSealFound, TxErr)) return false;
			if (!bSealFound) { TxErr = TEXT("未找到指定印实例"); return false; }
			if (Seal.Category != Category) { TxErr = TEXT("印实例类别与目标槽位不匹配"); return false; }

			// 硬防一印多装（查询失败严格闭合回滚）
			FString EquippedOwner;
			FSQLitePreparedStatement UsedQ = TxDb.PrepareStatement(
				TEXT("SELECT HeroId FROM HeroEquippedSeals WHERE SealInstanceId = $sid LIMIT 1;"));
			if (!UsedQ.IsValid() || !UsedQ.SetBindingValueByName(TEXT("$sid"), SealInstanceId))
			{
				TxErr = TxDb.GetLastError();
				return false;
			}
			const int64 UsedRes = UsedQ.Execute([&EquippedOwner](const FSQLitePreparedStatement& Row)
			{
				Row.GetColumnValueByIndex(0, EquippedOwner);
				return ESQLitePreparedStatementExecuteRowResult::Stop;
			});
			if (UsedRes == INDEX_NONE)
			{
				TxErr = TxDb.GetLastError();
				return false;
			}
			if (!EquippedOwner.IsEmpty())
			{
				TxErr = FString::Printf(TEXT("印实例 %lld 已装配在武将 %s 上，禁止一印多装"), SealInstanceId, *EquippedOwner);
				return false;
			}

			// 构造替换后的候选槽位（查询失败严格闭合回滚，严禁使用不完整候选继续校验）
			TArray<FHeroKillSealSlot> CandidateSlots;
			int64 OldInstanceInSlot = 0;
			int32 OldStarInSlot = 0;
			FSQLitePreparedStatement CurQ = TxDb.PrepareStatement(
				TEXT("SELECT e.SlotCategory, e.SlotIndex, e.SealInstanceId, s.SealId, s.Star, s.Level ")
				TEXT("FROM HeroEquippedSeals e JOIN SealInventory s ON e.SealInstanceId = s.SealInstanceId WHERE e.HeroId = $hid;"));
			if (!CurQ.IsValid() || !CurQ.SetBindingValueByName(TEXT("$hid"), HeroId))
			{
				TxErr = TxDb.GetLastError();
				return false;
			}
			const int64 CurRes = CurQ.Execute([&](const FSQLitePreparedStatement& Row)
			{
				int32 CatInt = 0, Idx = 0, Star = 1, Lv = 1;
				int64 InstId = 0;
				FString Sid;
				Row.GetColumnValueByIndex(0, CatInt);
				Row.GetColumnValueByIndex(1, Idx);
				Row.GetColumnValueByIndex(2, InstId);
				Row.GetColumnValueByIndex(3, Sid);
				Row.GetColumnValueByIndex(4, Star);
				Row.GetColumnValueByIndex(5, Lv);
				const EHeroKillSealCategory CurCat = (CatInt == 0) ? EHeroKillSealCategory::Main : EHeroKillSealCategory::Support;
				if (CurCat == Category && Idx == SlotIndex)
				{
					OldInstanceInSlot = InstId;
					OldStarInSlot = Star;
					return ESQLitePreparedStatementExecuteRowResult::Continue;
				}
				CandidateSlots.Add({ CurCat, Idx, Sid, Lv });
				return ESQLitePreparedStatementExecuteRowResult::Continue;
			});
			if (CurRes == INDEX_NONE)
			{
				TxErr = TxDb.GetLastError();
				return false;
			}
			CandidateSlots.Add({ Category, SlotIndex, Seal.SealId, Seal.Level });

			const FHeroKillLoadoutValidationReport Report = FHeroKillLoadoutValidator::ValidateSingleHero(
				EHeroKillLoadoutMode::Official, HeroId, Hero.Star, Hero.Level, CandidateSlots, Snapshot, true);
			if (!Report.bValid)
			{
				TxErr = Report.SlotIssues.Num() > 0 ? Report.SlotIssues[0].Reason : Report.HeroIssueReason;
				return false;
			}

			// 严格核验库存星级、启用状态与静态定义一致，避免错星或禁用实例入槽。
			if (Category == EHeroKillSealCategory::Main)
			{
				const FHeroKillMainSealDefinition* Def = Snapshot.MainSealsById.Find(Seal.SealId);
				if (Def == nullptr || !Def->bEnabled || Def->bInnateExclusive || Def->Star < 1 || Def->Star > 5 || Def->Star != Seal.Star)
				{
					TxErr = FString::Printf(TEXT("主印实例 %s 定义缺失、已禁用、专属或星级与定义不符"), *Seal.SealId);
					return false;
				}
			}
			else
			{
				const FHeroKillSupportSealDefinition* Def = Snapshot.SupportSealsById.Find(Seal.SealId);
				if (Def == nullptr || !Def->bEnabled || Def->Star < 1 || Def->Star > 5 || Def->Star != Seal.Star)
				{
					TxErr = FString::Printf(TEXT("辅印实例 %s 定义缺失、已禁用或星级与定义不符"), *Seal.SealId);
					return false;
				}
			}

			// 若替换已有槽位且非调试免费模式，必须存在拆印费配置并原子扣除
			if (OldInstanceInSlot > 0)
			{
				if (!bFreeDebugReplace)
				{
					const int64* Fee = Config.DetachIngotFeesByStar.Find(OldStarInSlot);
					if (Fee == nullptr)
					{
						TxErr = FString::Printf(TEXT("缺少 %d 星拆印元宝费配置，拒绝静默跳过扣费"), OldStarInSlot);
						return false;
					}
					if (!HeroKillStorageInternal::SpendCurrencyInTx(TxDb, EHeroKillCurrencyType::Ingot, *Fee, Attempts, bBusy, TxErr))
					{
						return false;
					}
				}
				FSQLitePreparedStatement Del = TxDb.PrepareStatement(
					TEXT("DELETE FROM HeroEquippedSeals WHERE HeroId = $hid AND SlotCategory = $cat AND SlotIndex = $idx;"));
				int64 DelChanges = 0;
				if (!Del.IsValid()
					|| !Del.SetBindingValueByName(TEXT("$hid"), HeroId)
					|| !Del.SetBindingValueByName(TEXT("$cat"), static_cast<int32>(Category))
					|| !Del.SetBindingValueByName(TEXT("$idx"), SlotIndex)
					|| !HeroKillStorageInternal::StepStatementWithRetry(Del, 2, 10, Attempts, bBusy, TxErr, TxDb)
					|| !HeroKillStorageInternal::QueryLastChangeCountInTx(TxDb, DelChanges, TxErr)
					|| DelChanges != 1)
				{
					TxErr = TxErr.IsEmpty() ? TEXT("替换拆下旧印未命中预期槽位") : TxErr;
					return false;
				}
			}

			FSQLitePreparedStatement Ins = TxDb.PrepareStatement(
				TEXT("INSERT INTO HeroEquippedSeals (HeroId, SlotCategory, SlotIndex, SealInstanceId) VALUES ($hid, $cat, $idx, $sid);"));
			int64 InsChanges = 0;
			if (!Ins.IsValid()
				|| !Ins.SetBindingValueByName(TEXT("$hid"), HeroId)
				|| !Ins.SetBindingValueByName(TEXT("$cat"), static_cast<int32>(Category))
				|| !Ins.SetBindingValueByName(TEXT("$idx"), SlotIndex)
				|| !Ins.SetBindingValueByName(TEXT("$sid"), SealInstanceId)
				|| !HeroKillStorageInternal::StepStatementWithRetry(Ins, 2, 10, Attempts, bBusy, TxErr, TxDb)
				|| !HeroKillStorageInternal::QueryLastChangeCountInTx(TxDb, InsChanges, TxErr)
				|| InsChanges != 1)
			{
				TxErr = TxErr.IsEmpty() ? TEXT("写入新装配印槽失败") : TxErr;
				return false;
			}
			return true;
		});
}

FHeroKillStorageResult FHeroKillProgressionService::DetachSealFromHero(
	const FString& HeroId,
	EHeroKillSealCategory Category,
	int32 SlotIndex,
	bool bFreeDebugDetach)
{
	return HeroKillStorageInternal::RunWriteTransactionWithConnection(
		Storage.IsOpen(), Storage.GetActiveSchemaVersion(), Storage.GetPaths(), Storage.GetOptions(),
		Storage.GetOptions().bAutoBackupOnWrite,
		[this, &HeroId, Category, SlotIndex, bFreeDebugDetach](FSQLiteDatabase& TxDb, int32& Attempts, bool& bBusy, FString& TxErr) -> bool
		{
			int32 OldStar = 0;
			bool bFound = false;
			FSQLitePreparedStatement Q = TxDb.PrepareStatement(
				TEXT("SELECT s.Star FROM HeroEquippedSeals e JOIN SealInventory s ON e.SealInstanceId = s.SealInstanceId ")
				TEXT("WHERE e.HeroId = $hid AND e.SlotCategory = $cat AND e.SlotIndex = $idx LIMIT 1;"));
			if (!Q.IsValid() || !Q.SetBindingValueByName(TEXT("$hid"), HeroId) || !Q.SetBindingValueByName(TEXT("$cat"), static_cast<int32>(Category)) || !Q.SetBindingValueByName(TEXT("$idx"), SlotIndex))
			{
				TxErr = TxDb.GetLastError();
				return false;
			}
			const int64 QRes = Q.Execute([&](const FSQLitePreparedStatement& Row) { Row.GetColumnValueByIndex(0, OldStar); bFound = true; return ESQLitePreparedStatementExecuteRowResult::Stop; });
			if (QRes == INDEX_NONE) { TxErr = TxDb.GetLastError(); return false; }
			if (!bFound) { TxErr = TEXT("该槽位未装备任何印"); return false; }

			if (!bFreeDebugDetach)
			{
				const int64* Fee = Config.DetachIngotFeesByStar.Find(OldStar);
				if (Fee == nullptr)
				{
					TxErr = FString::Printf(TEXT("缺少 %d 星拆印元宝费配置，拒绝静默跳过扣费"), OldStar);
					return false;
				}
				if (!HeroKillStorageInternal::SpendCurrencyInTx(TxDb, EHeroKillCurrencyType::Ingot, *Fee, Attempts, bBusy, TxErr))
				{
					return false;
				}
			}
			FSQLitePreparedStatement Del = TxDb.PrepareStatement(
				TEXT("DELETE FROM HeroEquippedSeals WHERE HeroId = $hid AND SlotCategory = $cat AND SlotIndex = $idx;"));
			int64 DelChanges = 0;
			if (!Del.IsValid() || !Del.SetBindingValueByName(TEXT("$hid"), HeroId) || !Del.SetBindingValueByName(TEXT("$cat"), static_cast<int32>(Category)) || !Del.SetBindingValueByName(TEXT("$idx"), SlotIndex)
				|| !HeroKillStorageInternal::StepStatementWithRetry(Del, 2, 10, Attempts, bBusy, TxErr, TxDb)
				|| !HeroKillStorageInternal::QueryLastChangeCountInTx(TxDb, DelChanges, TxErr)
				|| DelChanges != 1)
			{
				TxErr = TxErr.IsEmpty() ? TEXT("拆印删除槽位未命中预期记录") : TxErr;
				return false;
			}
			return true;
		});
}

FHeroKillStorageResult FHeroKillProgressionService::PurchaseSealFromShop(const FString& ItemId, int64& OutSealInstanceId)
{
	OutSealInstanceId = 0;
	return HeroKillStorageInternal::RunWriteTransactionWithConnection(
		Storage.IsOpen(), Storage.GetActiveSchemaVersion(), Storage.GetPaths(), Storage.GetOptions(),
		Storage.GetOptions().bAutoBackupOnWrite,
		[this, &ItemId, &OutSealInstanceId](FSQLiteDatabase& TxDb, int32& Attempts, bool& bBusy, FString& TxErr) -> bool
		{
			const FHeroKillShopPriceEntry* Entry = Config.ShopPricesByItemId.Find(ItemId);
			if (Entry == nullptr)
			{
				TxErr = FString::Printf(TEXT("商店中不存在商品 %s"), *ItemId);
				return false;
			}
			if (Entry->ItemType != TEXT("MainSeal") && Entry->ItemType != TEXT("SupportSeal"))
			{
				TxErr = FString::Printf(TEXT("商店商品 %s 类别非法：%s"), *ItemId, *Entry->ItemType);
				return false;
			}
			if (!HeroKillStorageInternal::SpendCurrencyInTx(TxDb, Entry->Currency, Entry->Price, Attempts, bBusy, TxErr))
			{
				return false;
			}
			const EHeroKillSealCategory Cat = (Entry->ItemType == TEXT("MainSeal"))
				? EHeroKillSealCategory::Main
				: EHeroKillSealCategory::Support;
			return HeroKillStorageInternal::InsertSealInstanceInTx(
				TxDb, Entry->ItemId, Cat, Entry->Star, 1, TEXT("Shop"), OutSealInstanceId, Attempts, bBusy, TxErr, StaticSnapshot, &Config);
		});
}

FHeroKillLoadoutValidationReport FHeroKillProgressionService::ValidateAiVirtualLoadout(
	const FString& HeroId,
	int32 HeroStar,
	int32 HeroLevel,
	const TArray<FHeroKillSealSlot>& Slots,
	const FHeroKillGameDataSnapshot& Snapshot)
{
	return FHeroKillLoadoutValidator::ValidateSingleHero(
		EHeroKillLoadoutMode::Official, HeroId, HeroStar, HeroLevel, Slots, Snapshot, true);
}
