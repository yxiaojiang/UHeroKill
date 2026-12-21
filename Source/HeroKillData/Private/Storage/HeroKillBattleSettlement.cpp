// 版权与工程归属：HeroKill
// 职责：实现 B30 开发调试免费持久化操作与 BattleId 单事务幂等终局结算发奖入口（自 HeroKillProgressionService 拆分，保持单文件职责单一且 < 800 行）。
// 依赖：HeroKillProgressionService.h 与 HeroKillStorageInternal.h。
// 生命周期边界：独立编译单元，不持有持久连接；所有写操作均在 BEGIN IMMEDIATE 事务内原子提交或回滚。

#include "Storage/HeroKillProgressionService.h"

#include "Storage/HeroKillStorageInternal.h"

FHeroKillStorageResult FHeroKillProgressionService::DebugSetHeroStarAndLevel(
	const FString& HeroId,
	int32 NewStar,
	int32 NewLevel,
	TArray<int64>& OutAutoDetachedSealInstanceIds)
{
	OutAutoDetachedSealInstanceIds.Reset();
	return HeroKillStorageInternal::RunWriteTransactionWithConnection(
		Storage.IsOpen(), Storage.GetActiveSchemaVersion(), Storage.GetPaths(), Storage.GetOptions(),
		Storage.GetOptions().bAutoBackupOnWrite,
		[&HeroId, NewStar, NewLevel, &OutAutoDetachedSealInstanceIds](FSQLiteDatabase& TxDb, int32& Attempts, bool& bBusy, FString& TxErr) -> bool
		{
			int32 AllowedMain = 0, AllowedSupport = 0;
			if (!FHeroKillHeroDefinition::GetOfficialSealSlotsForStar(NewStar, AllowedMain, AllowedSupport))
			{
				TxErr = FString::Printf(TEXT("调试星级 %d 越界（1..5）"), NewStar);
				return false;
			}
			if (NewLevel < 1 || NewLevel > 50)
			{
				TxErr = FString::Printf(TEXT("调试等级 %d 越界（1..50）"), NewLevel);
				return false;
			}

			// 降星/降级时自动免费卸下越界槽位与超过新武将等级的辅印（查询失败按失败闭合回滚）。
			TArray<int64> ToDetach;
			FSQLitePreparedStatement Q = TxDb.PrepareStatement(
				TEXT("SELECT e.SlotCategory, e.SlotIndex, e.SealInstanceId, s.Level FROM HeroEquippedSeals e ")
				TEXT("JOIN SealInventory s ON e.SealInstanceId = s.SealInstanceId WHERE e.HeroId = $hid;"));
			if (!Q.IsValid() || !Q.SetBindingValueByName(TEXT("$hid"), HeroId))
			{
				TxErr = TxDb.GetLastError();
				return false;
			}
			const int64 QRes = Q.Execute([&](const FSQLitePreparedStatement& Row)
			{
				int32 CatInt = 0, Idx = 0, Lv = 1;
				int64 InstId = 0;
				Row.GetColumnValueByIndex(0, CatInt);
				Row.GetColumnValueByIndex(1, Idx);
				Row.GetColumnValueByIndex(2, InstId);
				Row.GetColumnValueByIndex(3, Lv);
				const bool bMain = (CatInt == 0);
				const bool bOutOfSlot = Idx >= (bMain ? AllowedMain : AllowedSupport);
				const bool bOverLevel = (!bMain && Lv > NewLevel);
				if (bOutOfSlot || bOverLevel)
				{
					ToDetach.Add(InstId);
				}
				return ESQLitePreparedStatementExecuteRowResult::Continue;
			});
			if (QRes == INDEX_NONE)
			{
				TxErr = TxDb.GetLastError();
				return false;
			}
			for (int64 InstId : ToDetach)
			{
				FSQLitePreparedStatement Del = TxDb.PrepareStatement(TEXT("DELETE FROM HeroEquippedSeals WHERE SealInstanceId = $sid;"));
				int64 DelChanges = 0;
				if (!Del.IsValid() || !Del.SetBindingValueByName(TEXT("$sid"), InstId)
					|| !HeroKillStorageInternal::StepStatementWithRetry(Del, 2, 10, Attempts, bBusy, TxErr, TxDb)
					|| !HeroKillStorageInternal::QueryLastChangeCountInTx(TxDb, DelChanges, TxErr)
					|| DelChanges != 1)
				{
					TxErr = TxErr.IsEmpty() ? TEXT("自动卸下越界印实例未命中预期记录") : TxErr;
					return false;
				}
				OutAutoDetachedSealInstanceIds.Add(InstId);
			}

			FSQLitePreparedStatement Upd = TxDb.PrepareStatement(
				TEXT("UPDATE HeroRoster SET Star = $st, Level = $lv, UpdatedAt = $ts WHERE HeroId = $hid;"));
			int64 UpdChanges = 0;
			if (!Upd.IsValid() || !Upd.SetBindingValueByName(TEXT("$st"), NewStar) || !Upd.SetBindingValueByName(TEXT("$lv"), NewLevel)
				|| !Upd.SetBindingValueByName(TEXT("$ts"), HeroKillStorageInternal::MakeUtcIsoTimestamp()) || !Upd.SetBindingValueByName(TEXT("$hid"), HeroId)
				|| !HeroKillStorageInternal::StepStatementWithRetry(Upd, 2, 10, Attempts, bBusy, TxErr, TxDb)
				|| !HeroKillStorageInternal::QueryLastChangeCountInTx(TxDb, UpdChanges, TxErr)
				|| UpdChanges != 1)
			{
				TxErr = TxErr.IsEmpty() ? TEXT("调试修改星级等级未命中武将档案") : TxErr;
				return false;
			}
			return true;
		});
}

FHeroKillStorageResult FHeroKillProgressionService::DebugGrantCurrency(int64 GoldDelta, int64 IngotDelta)
{
	return HeroKillStorageInternal::RunWriteTransactionWithConnection(
		Storage.IsOpen(), Storage.GetActiveSchemaVersion(), Storage.GetPaths(), Storage.GetOptions(),
		Storage.GetOptions().bAutoBackupOnWrite,
		[GoldDelta, IngotDelta](FSQLiteDatabase& TxDb, int32& Attempts, bool& bBusy, FString& TxErr) -> bool
		{
			FSQLitePreparedStatement Stmt = TxDb.PrepareStatement(
				TEXT("UPDATE PlayerProfiles SET Gold = MAX(0, Gold + $g), Ingot = MAX(0, Ingot + $i), UpdatedAt = $ts WHERE ProfileId = 'default';"));
			int64 Changes = 0;
			if (!Stmt.IsValid() || !Stmt.SetBindingValueByName(TEXT("$g"), GoldDelta) || !Stmt.SetBindingValueByName(TEXT("$i"), IngotDelta)
				|| !Stmt.SetBindingValueByName(TEXT("$ts"), HeroKillStorageInternal::MakeUtcIsoTimestamp())
				|| !HeroKillStorageInternal::StepStatementWithRetry(Stmt, 2, 10, Attempts, bBusy, TxErr, TxDb)
				|| !HeroKillStorageInternal::QueryLastChangeCountInTx(TxDb, Changes, TxErr)
				|| Changes != 1)
			{
				TxErr = TxErr.IsEmpty() ? TEXT("调试发放货币未命中默认档案") : TxErr;
				return false;
			}
			return true;
		});
}

FHeroKillStorageResult FHeroKillProgressionService::DebugGrantMaterial(const FString& MaterialId, int64 Delta)
{
	return HeroKillStorageInternal::RunWriteTransactionWithConnection(
		Storage.IsOpen(), Storage.GetActiveSchemaVersion(), Storage.GetPaths(), Storage.GetOptions(),
		Storage.GetOptions().bAutoBackupOnWrite,
		[this, &MaterialId, Delta](FSQLiteDatabase& TxDb, int32& Attempts, bool& bBusy, FString& TxErr) -> bool
		{
			if (MaterialId.IsEmpty() || !Config.MaterialsById.Contains(MaterialId))
			{
				TxErr = FString::Printf(TEXT("调试发放引用了未知材料 %s"), *MaterialId);
				return false;
			}
			FSQLitePreparedStatement Stmt = TxDb.PrepareStatement(
				TEXT("INSERT INTO MaterialInventory (MaterialId, Quantity, UpdatedAt) VALUES ($m, MAX(0, $d), $ts) ")
				TEXT("ON CONFLICT(MaterialId) DO UPDATE SET Quantity = MAX(0, Quantity + $d), UpdatedAt = excluded.UpdatedAt;"));
			if (!Stmt.IsValid() || !Stmt.SetBindingValueByName(TEXT("$m"), MaterialId) || !Stmt.SetBindingValueByName(TEXT("$d"), Delta)
				|| !Stmt.SetBindingValueByName(TEXT("$ts"), HeroKillStorageInternal::MakeUtcIsoTimestamp())
				|| !HeroKillStorageInternal::StepStatementWithRetry(Stmt, 2, 10, Attempts, bBusy, TxErr, TxDb))
			{
				TxErr = TxErr.IsEmpty() ? TxDb.GetLastError() : TxErr;
				return false;
			}
			return true;
		});
}

FHeroKillStorageResult FHeroKillProgressionService::DebugGrantSeal(
	const FString& SealId,
	EHeroKillSealCategory Category,
	int32 Star,
	int32 Level,
	int64& OutSealInstanceId)
{
	OutSealInstanceId = 0;
	return HeroKillStorageInternal::RunWriteTransactionWithConnection(
		Storage.IsOpen(), Storage.GetActiveSchemaVersion(), Storage.GetPaths(), Storage.GetOptions(),
		Storage.GetOptions().bAutoBackupOnWrite,
		[this, &SealId, Category, Star, Level, &OutSealInstanceId](FSQLiteDatabase& TxDb, int32& Attempts, bool& bBusy, FString& TxErr) -> bool
		{
			return HeroKillStorageInternal::InsertSealInstanceInTx(TxDb, SealId, Category, Star, Level, TEXT("B30Debug"), OutSealInstanceId, Attempts, bBusy, TxErr, StaticSnapshot, &Config);
		});
}

FHeroKillStorageResult FHeroKillProgressionService::DebugResetAllProgression(bool bConfirmed)
{
	if (!bConfirmed)
	{
		FHeroKillStorageResult Res;
		Res.bSuccess = false;
		Res.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
		Res.Message = TEXT("B30 重置养成需要显式二次确认（bConfirmed=true）");
		return Res;
	}
	return HeroKillStorageInternal::RunWriteTransactionWithConnection(
		Storage.IsOpen(), Storage.GetActiveSchemaVersion(), Storage.GetPaths(), Storage.GetOptions(),
		Storage.GetOptions().bAutoBackupOnWrite,
		[](FSQLiteDatabase& TxDb, int32& Attempts, bool& bBusy, FString& TxErr) -> bool
		{
			static const TCHAR* Sqls[] = {
				TEXT("DELETE FROM HeroEquippedSeals;"),
				TEXT("DELETE FROM SealInventory;"),
				TEXT("DELETE FROM MaterialInventory;"),
				TEXT("DELETE FROM HeroRoster;"),
				TEXT("UPDATE PlayerProfiles SET Gold = 0, Ingot = 0, StarterGrantApplied = 0 WHERE ProfileId = 'default';")
			};
			for (const TCHAR* Sql : Sqls)
			{
				if (!HeroKillStorageInternal::ExecuteSqlWithRetry(TxDb, Sql, 2, 10, Attempts, bBusy, TxErr))
				{
					return false;
				}
			}
			return true;
		});
}

FHeroKillBattleSettlementResult FHeroKillProgressionService::SettleAndRecordBattleOutcome(const FHeroKillBattleSettlementRequest& Request)
{
	FHeroKillBattleSettlementResult Out;
	if (Request.BattleId <= 0)
	{
		Out.Storage.bSuccess = false;
		Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
		Out.Storage.Message = TEXT("BattleId 必须为正整数");
		return Out;
	}

	const bool bValidOutcome = (Request.Outcome == TEXT("Victory")
		|| Request.Outcome == TEXT("Defeat")
		|| Request.Outcome == TEXT("DrawExhausted")
		|| Request.Outcome == TEXT("DrawRoundLimit"));
	if (!bValidOutcome)
	{
		Out.Storage.bSuccess = false;
		Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
		Out.Storage.Message = FString::Printf(TEXT("非法终局结果 Outcome：%s"), *Request.Outcome);
		return Out;
	}

	if (Request.RewardGold < 0 || Request.RewardIngot < 0 || Request.RewardHeroShards < 0 || Request.DropMaterialCount < 0)
	{
		Out.Storage.bSuccess = false;
		Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
		Out.Storage.Message = TEXT("奖励货币、元神或掉落材料数量不得为负数");
		return Out;
	}
	if (Request.RewardHeroShards > 0 && Request.RewardHeroShardHeroId.IsEmpty())
	{
		Out.Storage.bSuccess = false;
		Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
		Out.Storage.Message = TEXT("发放英雄元神时 RewardHeroShardHeroId 不得为空");
		return Out;
	}
	if (!Request.DropMaterialId.IsEmpty() && !Config.MaterialsById.Contains(Request.DropMaterialId))
	{
		Out.Storage.bSuccess = false;
		Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
		Out.Storage.Message = FString::Printf(TEXT("奖励引用了未知材料 %s"), *Request.DropMaterialId);
		return Out;
	}
	if (Request.DropMaterialCount > 0 && Request.DropMaterialId.IsEmpty())
	{
		Out.Storage.bSuccess = false;
		Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
		Out.Storage.Message = TEXT("掉落材料数量 > 0 时 DropMaterialId 不得为空");
		return Out;
	}
	for (const FHeroKillPreFixedSealDrop& Drop : Request.DroppedSeals)
	{
		const bool bValidCat = (Drop.Category == EHeroKillSealCategory::Main || Drop.Category == EHeroKillSealCategory::Support);
		if (!bValidCat || Drop.SealId.IsEmpty() || Drop.Star < 1 || Drop.Star > 5 || Drop.Level < 1 || Drop.Level > 50
			|| (Drop.Category == EHeroKillSealCategory::Main && Drop.Level != 1))
		{
			Out.Storage.bSuccess = false;
			Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
			Out.Storage.Message = FString::Printf(TEXT("预固定掉印条目非法：%s"), *Drop.SealId);
			return Out;
		}
		if (StaticSnapshot != nullptr)
		{
			if (Drop.Category == EHeroKillSealCategory::Main)
			{
				const FHeroKillMainSealDefinition* Def = StaticSnapshot->MainSealsById.Find(Drop.SealId);
				if (Def == nullptr || !Def->bEnabled || Def->bInnateExclusive || Def->Star < 1 || Def->Star > 5 || Def->Star != Drop.Star)
				{
					Out.Storage.bSuccess = false;
					Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
					Out.Storage.Message = FString::Printf(TEXT("预固定主印掉印定义非法或禁用：%s"), *Drop.SealId);
					return Out;
				}
			}
			else
			{
				const FHeroKillSupportSealDefinition* Def = StaticSnapshot->SupportSealsById.Find(Drop.SealId);
				if (Def == nullptr || !Def->bEnabled || Def->Star < 1 || Def->Star > 5 || Def->Star != Drop.Star)
				{
					Out.Storage.bSuccess = false;
					Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
					Out.Storage.Message = FString::Printf(TEXT("预固定辅印掉印定义非法或禁用：%s"), *Drop.SealId);
					return Out;
				}
			}
		}
	}

	// S27-R1-05：校验证实参与英雄、赢家、真人胜利身份及元神英雄对应关系。
	const bool bIsDraw = (Request.Outcome == TEXT("DrawExhausted") || Request.Outcome == TEXT("DrawRoundLimit"));
	const bool bIsVictory = (Request.Outcome == TEXT("Victory"));
	const bool bIsDefeat = (Request.Outcome == TEXT("Defeat"));
	if (bIsDraw && Request.WinnerSeat >= 0)
	{
		Out.Storage.bSuccess = false;
		Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
		Out.Storage.Message = TEXT("平局结算的 WinnerSeat 必须小于 0");
		return Out;
	}
	if (!Request.bIsSimulation && bIsVictory && Request.WinnerSeat < 0)
	{
		Out.Storage.bSuccess = false;
		Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
		Out.Storage.Message = TEXT("真人胜利结算必须指定合法 WinnerSeat");
		return Out;
	}
	if (!Request.bIsSimulation && bIsDefeat && Request.WinnerSeat < 0)
	{
		Out.Storage.bSuccess = false;
		Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
		Out.Storage.Message = TEXT("战败结算必须指定合法敌方 WinnerSeat");
		return Out;
	}

	// S27-R1-05：当前双人非模拟结算必须同时声明双方席位英雄并提交一一对应的 2 名对立参与者，杜绝漏报对手或同阵营发奖。
	if (!Request.bIsSimulation)
	{
		if (Request.Seat0HeroId.IsEmpty() || Request.Seat1HeroId.IsEmpty())
		{
			Out.Storage.bSuccess = false;
			Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
			Out.Storage.Message = TEXT("非模拟双人结算必须同时声明 Seat0HeroId 与 Seat1HeroId");
			return Out;
		}
		if (Request.Participants.Num() != 2)
		{
			Out.Storage.bSuccess = false;
			Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
			Out.Storage.Message = FString::Printf(TEXT("非模拟双人结算必须包含双方完整 2 名参与者（实际 %d）"), Request.Participants.Num());
			return Out;
		}
	}

	if (!Request.Participants.IsEmpty())
	{
		TSet<int32> SeenSeats;
		int32 HumanCount = 0;
		const FHeroKillBattleParticipantInput* Seat0Part = nullptr;
		const FHeroKillBattleParticipantInput* Seat1Part = nullptr;
		const FHeroKillBattleParticipantInput* WinnerPart = nullptr;
		const FHeroKillBattleParticipantInput* HumanPart = nullptr;
		for (const FHeroKillBattleParticipantInput& P : Request.Participants)
		{
			if (P.Seat < 0 || SeenSeats.Contains(P.Seat) || P.HeroId.IsEmpty())
			{
				Out.Storage.bSuccess = false;
				Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
				Out.Storage.Message = TEXT("结算参与者座位号非法/重复或 HeroId 为空");
				return Out;
			}
			if (!Request.bIsSimulation && P.Seat > 1)
			{
				Out.Storage.bSuccess = false;
				Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
				Out.Storage.Message = FString::Printf(TEXT("当前双人非模拟结算不接受越界座位号：%d"), P.Seat);
				return Out;
			}
			if (StaticSnapshot != nullptr)
			{
				const FHeroKillHeroDefinition* HeroDef = StaticSnapshot->HeroesById.Find(P.HeroId);
				if (HeroDef == nullptr || !HeroDef->bEnabled)
				{
					Out.Storage.bSuccess = false;
					Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
					Out.Storage.Message = FString::Printf(TEXT("结算参与者引用了未知或禁用英雄：%s"), *P.HeroId);
					return Out;
				}
			}
			SeenSeats.Add(P.Seat);
			if (P.Seat == 0) Seat0Part = &P;
			if (P.Seat == 1) Seat1Part = &P;
			if (P.Seat == Request.WinnerSeat) WinnerPart = &P;
			if (P.bIsHuman)
			{
				++HumanCount;
				HumanPart = &P;
			}
		}
		if (!Request.bIsSimulation)
		{
			if (Seat0Part == nullptr || Seat1Part == nullptr)
			{
				Out.Storage.bSuccess = false;
				Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
				Out.Storage.Message = TEXT("非模拟双人结算必须同时覆盖座位 0 与座位 1");
				return Out;
			}
			if (Seat0Part->HeroId != Request.Seat0HeroId || Seat1Part->HeroId != Request.Seat1HeroId)
			{
				Out.Storage.bSuccess = false;
				Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
				Out.Storage.Message = TEXT("结算参与者 HeroId 与声明的 Seat0HeroId / Seat1HeroId 不一致");
				return Out;
			}
			const FString Faction0 = Seat0Part->Faction.TrimStartAndEnd();
			const FString Faction1 = Seat1Part->Faction.TrimStartAndEnd();
			if (Faction0.IsEmpty() || Faction1.IsEmpty() || Faction0.Equals(Faction1, ESearchCase::IgnoreCase))
			{
				Out.Storage.bSuccess = false;
				Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
				Out.Storage.Message = TEXT("非模拟双人结算双方阵营必须非空且相互对立");
				return Out;
			}
			if (HumanCount != 1)
			{
				Out.Storage.bSuccess = false;
				Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
				Out.Storage.Message = FString::Printf(TEXT("非模拟结算必须且只能包含一名真人参与者（实际 %d）"), HumanCount);
				return Out;
			}
		}
		if (Request.WinnerSeat >= 0 && WinnerPart == nullptr)
		{
			Out.Storage.bSuccess = false;
			Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
			Out.Storage.Message = TEXT("WinnerSeat 不在 Participants 列表中");
			return Out;
		}
		if (!Request.bIsSimulation && HumanPart != nullptr && WinnerPart != nullptr)
		{
			const bool bHumanWon = (WinnerPart->Seat == HumanPart->Seat);
			if (bIsVictory && !bHumanWon)
			{
				Out.Storage.bSuccess = false;
				Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
				Out.Storage.Message = TEXT("Victory 结算的赢家必须是真人席位");
				return Out;
			}
			if (bIsDefeat && bHumanWon)
			{
				Out.Storage.bSuccess = false;
				Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
				Out.Storage.Message = TEXT("Defeat 结算的赢家不能是真人席位");
				return Out;
			}
		}
		if (!Request.bIsSimulation && bIsVictory && Request.RewardHeroShards > 0 && HumanPart != nullptr)
		{
			const FString HumanFaction = HumanPart->Faction.TrimStartAndEnd();
			const bool bMatchesRewardHero = Request.Participants.ContainsByPredicate([&](const FHeroKillBattleParticipantInput& P)
			{
				return P.HeroId == Request.RewardHeroShardHeroId
					&& (P.bIsHuman || (!HumanFaction.IsEmpty() && P.Faction.TrimStartAndEnd().Equals(HumanFaction, ESearchCase::IgnoreCase)));
			});
			if (!bMatchesRewardHero)
			{
				Out.Storage.bSuccess = false;
				Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
				Out.Storage.Message = FString::Printf(TEXT("元神奖励英雄 %s 不属于本次真人胜利方参与者"), *Request.RewardHeroShardHeroId);
				return Out;
			}
		}
	}

	if (!Request.bIsSimulation && bIsVictory && Request.RewardHeroShards > 0 && StaticSnapshot != nullptr)
	{
		const FHeroKillHeroDefinition* ShardHero = StaticSnapshot->HeroesById.Find(Request.RewardHeroShardHeroId);
		if (ShardHero == nullptr || !ShardHero->bEnabled)
		{
			Out.Storage.bSuccess = false;
			Out.Storage.ErrorCode = EHeroKillStorageErrorCode::InvalidInput;
			Out.Storage.Message = FString::Printf(TEXT("元神奖励引用了未知或禁用英雄：%s"), *Request.RewardHeroShardHeroId);
			return Out;
		}
	}

	// S27-R1-04：模拟局绝不写入真人战绩、库存、余额、备份或占用真人局号。
	if (Request.bIsSimulation)
	{
		Out.Storage.bSuccess = true;
		Out.Storage.bPrimaryCommitted = false;
		Out.Storage.bBackupSucceeded = false;
		Out.bSimulatedIsolated = true;
		Out.bRewardsApplied = false;
		Out.bAlreadySettled = false;
		Out.Storage.Message = TEXT("模拟局已隔离，未写入真人存档或占用真人 BattleId");
		return Out;
	}

	TArray<int64> PendingGrantedSealIds;
	bool bPendingRewardsApplied = false;
	bool bPendingAlreadySettled = false;

	Out.Storage = HeroKillStorageInternal::RunWriteTransactionWithConnection(
		Storage.IsOpen(), Storage.GetActiveSchemaVersion(), Storage.GetPaths(), Storage.GetOptions(),
		Storage.GetOptions().bAutoBackupOnWrite,
		[this, &Request, &PendingGrantedSealIds, &bPendingRewardsApplied, &bPendingAlreadySettled](FSQLiteDatabase& TxDb, int32& Attempts, bool& bBusy, FString& TxErr) -> bool
		{
			PendingGrantedSealIds.Reset();
			bPendingRewardsApplied = false;
			bPendingAlreadySettled = false;

			// 幂等检查：BattleId 已存在时直接返回成功，不重复发奖（查询错误严格闭合）
			int32 Existing = 0;
			FSQLitePreparedStatement Check = TxDb.PrepareStatement(TEXT("SELECT 1 FROM BattleRecords WHERE BattleId = $bid LIMIT 1;"));
			if (!Check.IsValid() || !Check.SetBindingValueByName(TEXT("$bid"), Request.BattleId))
			{
				TxErr = TxDb.GetLastError();
				return false;
			}
			const int64 CheckRes = Check.Execute([&Existing](const FSQLitePreparedStatement&) { Existing = 1; return ESQLitePreparedStatementExecuteRowResult::Stop; });
			if (CheckRes == INDEX_NONE)
			{
				TxErr = TxDb.GetLastError();
				return false;
			}
			if (Existing == 1)
			{
				bPendingAlreadySettled = true;
				return true;
			}

			const bool bGrantRewards = (Request.Outcome == TEXT("Victory"));
			const int64 EffGold = bGrantRewards ? Request.RewardGold : 0;
			const int64 EffIngot = bGrantRewards ? Request.RewardIngot : 0;
			const int64 EffShards = bGrantRewards ? Request.RewardHeroShards : 0;
			const int64 EffMatCount = bGrantRewards ? Request.DropMaterialCount : 0;
			const int32 EffDropCount = bGrantRewards ? Request.DroppedSeals.Num() : 0;
			const FString RewardSummaryJson = FString::Printf(
				TEXT("{\"gold\":%lld,\"ingot\":%lld,\"shards\":%lld,\"materialCount\":%lld,\"dropCount\":%d}"),
				EffGold, EffIngot, EffShards, EffMatCount, EffDropCount);
			const FString NowIso = HeroKillStorageInternal::MakeUtcIsoTimestamp();

			// 1. BattleRecords
			{
				FSQLitePreparedStatement Stmt = TxDb.PrepareStatement(
					TEXT("INSERT INTO BattleRecords (BattleId, RuleSetId, ContentVersion, AlgorithmVersion, BattleSeed, Outcome, TotalRounds, WinnerSeat, Seat0HeroId, Seat1HeroId, LoadoutId, CreatedAt, PowerDiff, bIsSimulation, RewardGold, RewardIngot, RewardHeroShards, RewardSummaryJson) ")
					TEXT("VALUES ($bid, $rs, $cv, $av, $seed, $out, $rnd, $win, $h0, $h1, 0, $ts, $pd, $sim, $rg, $ri, $rsh, $rsum);"));
				if (!Stmt.IsValid()
					|| !Stmt.SetBindingValueByName(TEXT("$bid"), Request.BattleId)
					|| !Stmt.SetBindingValueByName(TEXT("$rs"), Request.RuleSetId)
					|| !Stmt.SetBindingValueByName(TEXT("$cv"), Request.ContentVersion)
					|| !Stmt.SetBindingValueByName(TEXT("$av"), Request.AlgorithmVersion)
					|| !Stmt.SetBindingValueByName(TEXT("$seed"), Request.BattleSeed)
					|| !Stmt.SetBindingValueByName(TEXT("$out"), Request.Outcome)
					|| !Stmt.SetBindingValueByName(TEXT("$rnd"), Request.TotalRounds)
					|| !Stmt.SetBindingValueByName(TEXT("$win"), Request.WinnerSeat)
					|| !Stmt.SetBindingValueByName(TEXT("$h0"), Request.Seat0HeroId)
					|| !Stmt.SetBindingValueByName(TEXT("$h1"), Request.Seat1HeroId)
					|| !Stmt.SetBindingValueByName(TEXT("$ts"), NowIso)
					|| !Stmt.SetBindingValueByName(TEXT("$pd"), Request.PowerDiff)
					|| !Stmt.SetBindingValueByName(TEXT("$sim"), Request.bIsSimulation ? 1 : 0)
					|| !Stmt.SetBindingValueByName(TEXT("$rg"), EffGold)
					|| !Stmt.SetBindingValueByName(TEXT("$ri"), EffIngot)
					|| !Stmt.SetBindingValueByName(TEXT("$rsh"), EffShards)
					|| !Stmt.SetBindingValueByName(TEXT("$rsum"), RewardSummaryJson)
					|| !HeroKillStorageInternal::StepStatementWithRetry(Stmt, 2, 10, Attempts, bBusy, TxErr, TxDb))
				{
					TxErr = TxErr.IsEmpty() ? TxDb.GetLastError() : TxErr;
					return false;
				}
			}

			// 2. BattleParticipants
			for (const FHeroKillBattleParticipantInput& P : Request.Participants)
			{
				FSQLitePreparedStatement Stmt = TxDb.PrepareStatement(
					TEXT("INSERT INTO BattleParticipants (BattleId, Seat, HeroId, Faction, bIsHuman, Star, Level, PowerScore, bSurvived) ")
					TEXT("VALUES ($bid, $seat, $hid, $fac, $hum, $st, $lv, $ps, $sur);"));
				if (!Stmt.IsValid()
					|| !Stmt.SetBindingValueByName(TEXT("$bid"), Request.BattleId)
					|| !Stmt.SetBindingValueByName(TEXT("$seat"), P.Seat)
					|| !Stmt.SetBindingValueByName(TEXT("$hid"), P.HeroId)
					|| !Stmt.SetBindingValueByName(TEXT("$fac"), P.Faction)
					|| !Stmt.SetBindingValueByName(TEXT("$hum"), P.bIsHuman ? 1 : 0)
					|| !Stmt.SetBindingValueByName(TEXT("$st"), P.Star)
					|| !Stmt.SetBindingValueByName(TEXT("$lv"), P.Level)
					|| !Stmt.SetBindingValueByName(TEXT("$ps"), P.PowerScore)
					|| !Stmt.SetBindingValueByName(TEXT("$sur"), P.bSurvived ? 1 : 0)
					|| !HeroKillStorageInternal::StepStatementWithRetry(Stmt, 2, 10, Attempts, bBusy, TxErr, TxDb))
				{
					TxErr = TxErr.IsEmpty() ? TxDb.GetLastError() : TxErr;
					return false;
				}
			}

			// 3. BattleActions
			for (const FHeroKillBattleActionInput& A : Request.Actions)
			{
				FSQLitePreparedStatement Stmt = TxDb.PrepareStatement(
					TEXT("INSERT INTO BattleActions (BattleId, ActionSeq, ActorSeat, ActionType, PayloadJson, ResultCode) ")
					TEXT("VALUES ($bid, $seq, $seat, $type, $pay, $res);"));
				if (!Stmt.IsValid()
					|| !Stmt.SetBindingValueByName(TEXT("$bid"), Request.BattleId)
					|| !Stmt.SetBindingValueByName(TEXT("$seq"), A.ActionSeq)
					|| !Stmt.SetBindingValueByName(TEXT("$seat"), A.ActorSeat)
					|| !Stmt.SetBindingValueByName(TEXT("$type"), A.ActionType)
					|| !Stmt.SetBindingValueByName(TEXT("$pay"), A.PayloadJson)
					|| !Stmt.SetBindingValueByName(TEXT("$res"), A.ResultCode)
					|| !HeroKillStorageInternal::StepStatementWithRetry(Stmt, 2, 10, Attempts, bBusy, TxErr, TxDb))
				{
					TxErr = TxErr.IsEmpty() ? TxDb.GetLastError() : TxErr;
					return false;
				}
			}

			// 4. SkillStatistics
			for (const FHeroKillSkillStatInput& S : Request.SkillStats)
			{
				FSQLitePreparedStatement Stmt = TxDb.PrepareStatement(
					TEXT("INSERT INTO SkillStatistics (BattleId, SourceKey, SourceId, SkillLevel, EvalUnit, FinalThresholdBp, TotalEvents, ConditionPassed, QuotaCostPassed, ConfirmedOrForced, EffectiveNaturalRolls, NaturalSuccesses, FinalEffectApplied, PlayerDeclined, TargetInvalidated, ForcedTestCount) ")
					TEXT("VALUES ($bid, $sk, $sid, $sl, $eu, $bp, $te, $cp, $qp, $cf, $en, $ns, $fa, $pd, $ti, $ft);"));
				if (!Stmt.IsValid()
					|| !Stmt.SetBindingValueByName(TEXT("$bid"), Request.BattleId)
					|| !Stmt.SetBindingValueByName(TEXT("$sk"), S.SourceKey)
					|| !Stmt.SetBindingValueByName(TEXT("$sid"), S.SourceId)
					|| !Stmt.SetBindingValueByName(TEXT("$sl"), S.SkillLevel)
					|| !Stmt.SetBindingValueByName(TEXT("$eu"), S.EvalUnit)
					|| !Stmt.SetBindingValueByName(TEXT("$bp"), S.FinalThresholdBp)
					|| !Stmt.SetBindingValueByName(TEXT("$te"), S.TotalEvents)
					|| !Stmt.SetBindingValueByName(TEXT("$cp"), S.ConditionPassed)
					|| !Stmt.SetBindingValueByName(TEXT("$qp"), S.QuotaCostPassed)
					|| !Stmt.SetBindingValueByName(TEXT("$cf"), S.ConfirmedOrForced)
					|| !Stmt.SetBindingValueByName(TEXT("$en"), S.EffectiveNaturalRolls)
					|| !Stmt.SetBindingValueByName(TEXT("$ns"), S.NaturalSuccesses)
					|| !Stmt.SetBindingValueByName(TEXT("$fa"), S.FinalEffectApplied)
					|| !Stmt.SetBindingValueByName(TEXT("$pd"), S.PlayerDeclined)
					|| !Stmt.SetBindingValueByName(TEXT("$ti"), S.TargetInvalidated)
					|| !Stmt.SetBindingValueByName(TEXT("$ft"), S.ForcedTestCount)
					|| !HeroKillStorageInternal::StepStatementWithRetry(Stmt, 2, 10, Attempts, bBusy, TxErr, TxDb))
				{
					TxErr = TxErr.IsEmpty() ? TxDb.GetLastError() : TxErr;
					return false;
				}
			}

			if (Request.bTestInjectMidTxFailure)
			{
				TxErr = TEXT("测试注入事务中途失败，整笔战绩与奖励回滚");
				return false;
			}

			// 5. 仅非模拟胜利发放预固定奖励
			if (bGrantRewards)
			{
				if (EffGold > 0 || EffIngot > 0)
				{
					FSQLitePreparedStatement W = TxDb.PrepareStatement(
						TEXT("UPDATE PlayerProfiles SET Gold = Gold + $g, Ingot = Ingot + $i, UpdatedAt = $ts WHERE ProfileId = 'default';"));
					int64 WalletChanges = 0;
					if (!W.IsValid() || !W.SetBindingValueByName(TEXT("$g"), EffGold) || !W.SetBindingValueByName(TEXT("$i"), EffIngot)
						|| !W.SetBindingValueByName(TEXT("$ts"), NowIso)
						|| !HeroKillStorageInternal::StepStatementWithRetry(W, 2, 10, Attempts, bBusy, TxErr, TxDb)
						|| !HeroKillStorageInternal::QueryLastChangeCountInTx(TxDb, WalletChanges, TxErr)
						|| WalletChanges != 1)
					{
						TxErr = TxErr.IsEmpty() ? TEXT("结算发放货币未命中默认档案") : TxErr;
						return false;
					}
				}
				if (EffShards > 0 && !Request.RewardHeroShardHeroId.IsEmpty())
				{
					if (StaticSnapshot == nullptr)
					{
						// 未绑定静态快照时禁止凭空插入未知英雄档案，仅允许给已存在档案累加元神。
						FSQLitePreparedStatement ExistsQ = TxDb.PrepareStatement(TEXT("SELECT 1 FROM HeroRoster WHERE HeroId = $h LIMIT 1;"));
						bool bHeroExists = false;
						if (!ExistsQ.IsValid() || !ExistsQ.SetBindingValueByName(TEXT("$h"), Request.RewardHeroShardHeroId)
							|| ExistsQ.Execute([&bHeroExists](const FSQLitePreparedStatement&) { bHeroExists = true; return ESQLitePreparedStatementExecuteRowResult::Stop; }) == INDEX_NONE
							|| !bHeroExists)
						{
							TxErr = FString::Printf(TEXT("未绑定静态快照且档案中不存在英雄 %s，拒绝创建未知英雄"), *Request.RewardHeroShardHeroId);
							return false;
						}
					}
					FSQLitePreparedStatement Sh = TxDb.PrepareStatement(
						TEXT("INSERT INTO HeroRoster (HeroId, Star, Level, Shards, Unlocked, UpdatedAt) VALUES ($h, 1, 1, $s, 1, $ts) ")
						TEXT("ON CONFLICT(HeroId) DO UPDATE SET Shards = Shards + $s, UpdatedAt = excluded.UpdatedAt;"));
					if (!Sh.IsValid() || !Sh.SetBindingValueByName(TEXT("$h"), Request.RewardHeroShardHeroId)
						|| !Sh.SetBindingValueByName(TEXT("$s"), EffShards) || !Sh.SetBindingValueByName(TEXT("$ts"), NowIso)
						|| !HeroKillStorageInternal::StepStatementWithRetry(Sh, 2, 10, Attempts, bBusy, TxErr, TxDb))
					{
						TxErr = TxErr.IsEmpty() ? TxDb.GetLastError() : TxErr;
						return false;
					}
				}
				if (!Request.DropMaterialId.IsEmpty() && Request.DropMaterialCount > 0)
				{
					FSQLitePreparedStatement M = TxDb.PrepareStatement(
						TEXT("INSERT INTO MaterialInventory (MaterialId, Quantity, UpdatedAt) VALUES ($m, $c, $ts) ")
						TEXT("ON CONFLICT(MaterialId) DO UPDATE SET Quantity = Quantity + $c, UpdatedAt = excluded.UpdatedAt;"));
					if (!M.IsValid() || !M.SetBindingValueByName(TEXT("$m"), Request.DropMaterialId)
						|| !M.SetBindingValueByName(TEXT("$c"), Request.DropMaterialCount) || !M.SetBindingValueByName(TEXT("$ts"), NowIso)
						|| !HeroKillStorageInternal::StepStatementWithRetry(M, 2, 10, Attempts, bBusy, TxErr, TxDb))
					{
						TxErr = TxErr.IsEmpty() ? TxDb.GetLastError() : TxErr;
						return false;
					}
				}
				for (const FHeroKillPreFixedSealDrop& Drop : Request.DroppedSeals)
				{
					int64 NewInstId = 0;
					if (!HeroKillStorageInternal::InsertSealInstanceInTx(
						TxDb, Drop.SealId, Drop.Category, Drop.Star, Drop.Level, TEXT("BattleDrop"), NewInstId, Attempts, bBusy, TxErr, StaticSnapshot, &Config))
					{
						return false;
					}
					PendingGrantedSealIds.Add(NewInstId);
				}
				bPendingRewardsApplied = true;
			}
			return true;
		});

	// S27-R1-05：仅当主库事务实际提交时才向外暴露发放结果，回滚时必须清空。
	if (Out.Storage.bPrimaryCommitted)
	{
		Out.bAlreadySettled = bPendingAlreadySettled;
		Out.bRewardsApplied = bPendingRewardsApplied;
		Out.GrantedSealInstanceIds = MoveTemp(PendingGrantedSealIds);
	}
	else
	{
		Out.bAlreadySettled = false;
		Out.bRewardsApplied = false;
		Out.GrantedSealInstanceIds.Reset();
	}
	return Out;
}

bool FHeroKillProgressionService::ComputeDeterministicBattleReward(
	int64 BattleId,
	int64 BattleSeed,
	int32 PowerDiff,
	const FString& RewardHeroId,
	const FHeroKillProgressionConfig& InConfig,
	FHeroKillBattleSettlementRequest& InOutRequest,
	FString& OutError)
{
	if (BattleId <= 0)
	{
		OutError = TEXT("BattleId 必须为正整数");
		return false;
	}
	const FHeroKillPowerDiffRewardTier* Matched = InConfig.PowerDiffRewards.FindByPredicate([PowerDiff](const FHeroKillPowerDiffRewardTier& Tier)
	{
		return PowerDiff >= Tier.MinPowerDiff && PowerDiff <= Tier.MaxPowerDiff;
	});
	if (Matched == nullptr)
	{
		OutError = FString::Printf(TEXT("未找到覆盖战力差 %d 的奖励档位"), PowerDiff);
		return false;
	}
	// 对局外确定性混合哈希 Hash(BattleId, BattleSeed)，绝不消耗局内三路随机流。
	uint64 H = static_cast<uint64>(BattleId) * 0x9E3779B97F4A7C15ULL;
	H ^= static_cast<uint64>(BattleSeed) + 0xBF58476D1CE4E5B9ULL + (H << 6) + (H >> 2);
	H = (H ^ (H >> 30)) * 0x94D049BB133111EBULL;
	H = H ^ (H >> 31);

	InOutRequest.BattleId = BattleId;
	InOutRequest.BattleSeed = BattleSeed;
	InOutRequest.PowerDiff = PowerDiff;
	InOutRequest.RewardGold = Matched->GoldReward;
	InOutRequest.RewardIngot = Matched->IngotReward;
	InOutRequest.RewardHeroShards = Matched->HeroShardReward;
	InOutRequest.RewardHeroShardHeroId = RewardHeroId;
	InOutRequest.DropMaterialId = Matched->DropMaterialId;
	InOutRequest.DropMaterialCount = Matched->DropMaterialCount;
	// 确定性附加小额金币波动（0..9）与预固定掉印（空候选显式表示无掉印；非空候选找不到合法定义必须报错）。
	if (Matched->HeroShardReward > 0 && RewardHeroId.IsEmpty())
	{
		OutError = TEXT("奖励档位包含元神奖励时 RewardHeroId 不得为空");
		return false;
	}
	InOutRequest.RewardGold += static_cast<int64>(H % 10ULL);
	InOutRequest.DroppedSeals.Reset();
	if (Matched->CandidateDropSealIds.Num() > 0)
	{
		const int32 PickIdx = static_cast<int32>((H >> 16) % static_cast<uint64>(Matched->CandidateDropSealIds.Num()));
		const FString& PickedSealId = Matched->CandidateDropSealIds[PickIdx];
		if (const FHeroKillPreFixedSealDrop* CatalogDrop = InConfig.DropSealCatalogById.Find(PickedSealId))
		{
			InOutRequest.DroppedSeals.Add(*CatalogDrop);
		}
		else if (const FHeroKillShopPriceEntry* Entry = InConfig.ShopPricesByItemId.Find(PickedSealId))
		{
			const EHeroKillSealCategory Cat = (Entry->ItemType == TEXT("MainSeal"))
				? EHeroKillSealCategory::Main
				: EHeroKillSealCategory::Support;
			InOutRequest.DroppedSeals.Add({ Entry->ItemId, Cat, Entry->Star, 1 });
		}
		else
		{
			OutError = FString::Printf(TEXT("掉印候选 %s 未在掉印目录或商店配置中找到合法定义"), *PickedSealId);
			return false;
		}
	}
	OutError.Reset();
	return true;
}
