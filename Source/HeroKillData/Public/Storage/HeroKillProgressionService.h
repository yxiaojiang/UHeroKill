// 版权与工程归属：HeroKill
// 职责：声明基于 V2 本地 SQLiteCore 的养成经济、唯一印实例装卸、宝具商店、B30 调试台与 BattleId 幂等终局结算服务。
// 依赖：UE Core、HeroKillStorageService.h、HeroKillProgressionConfig.h 与 HeroKillSingleHeroLoadout.h。
// 生命周期边界：借用外部 FHeroKillStorageService 引用，自身不持有数据库连接；所有写操作均在单事务 BEGIN IMMEDIATE 内完成。

#pragma once

#include "CoreMinimal.h"
#include "StaticData/HeroKillGameDataTypes.h"
#include "StaticData/HeroKillProgressionConfig.h"
#include "Storage/HeroKillStorageService.h"

/** 玩家货币钱包。 */
struct HEROKILLDATA_API FHeroKillWalletState
{
	int64 Gold = 0;
	int64 Ingot = 0;
	bool bStarterGrantApplied = false;
};

/** 武将养成档案状态。 */
struct HEROKILLDATA_API FHeroKillHeroRosterEntry
{
	FString HeroId;
	int32 Star = 1;
	int32 Level = 1;
	int64 Shards = 0;
	bool bUnlocked = true;
};

/** 唯一印实例记录。 */
struct HEROKILLDATA_API FHeroKillSealInstanceRecord
{
	int64 SealInstanceId = 0;
	FString SealId;
	EHeroKillSealCategory Category = EHeroKillSealCategory::Main;
	int32 Star = 1;
	int32 Level = 1;
	FString ObtainedSource;
};

/** 终局参与座位快照。 */
struct HEROKILLDATA_API FHeroKillBattleParticipantInput
{
	int32 Seat = 0;
	FString HeroId;
	FString Faction;
	bool bIsHuman = false;
	int32 Star = 1;
	int32 Level = 1;
	int32 PowerScore = 0;
	bool bSurvived = false;
};

/** 终局行动流水条目。 */
struct HEROKILLDATA_API FHeroKillBattleActionInput
{
	int32 ActionSeq = 0;
	int32 ActorSeat = 0;
	FString ActionType;
	FString PayloadJson;
	FString ResultCode;
};

/** 终局技能概率统计条目。 */
struct HEROKILLDATA_API FHeroKillSkillStatInput
{
	FString SourceKey;
	FString SourceId;
	int32 SkillLevel = 0;
	FString EvalUnit;
	int32 FinalThresholdBp = 0;
	int64 TotalEvents = 0;
	int64 ConditionPassed = 0;
	int64 QuotaCostPassed = 0;
	int64 ConfirmedOrForced = 0;
	int64 EffectiveNaturalRolls = 0;
	int64 NaturalSuccesses = 0;
	int64 FinalEffectApplied = 0;
	int64 PlayerDeclined = 0;
	int64 TargetInvalidated = 0;
	int64 ForcedTestCount = 0;
};

/** 终局结算与发奖统一请求（按 BattleId 单事务幂等）。 */
struct HEROKILLDATA_API FHeroKillBattleSettlementRequest
{
	int64 BattleId = 0;
	FString RuleSetId;
	FString ContentVersion;
	FString AlgorithmVersion;
	int64 BattleSeed = 0;
	/** "Victory" / "Defeat" / "DrawExhausted" / "DrawRoundLimit"。 */
	FString Outcome;
	int32 TotalRounds = 0;
	int32 WinnerSeat = -1;
	int32 PowerDiff = 0;
	bool bIsSimulation = false;
	FString Seat0HeroId;
	FString Seat1HeroId;
	TArray<FHeroKillBattleParticipantInput> Participants;
	TArray<FHeroKillBattleActionInput> Actions;
	TArray<FHeroKillSkillStatInput> SkillStats;
	/** 仅在 !bIsSimulation && Outcome == "Victory" 时发放。 */
	int64 RewardGold = 0;
	int64 RewardIngot = 0;
	int64 RewardHeroShards = 0;
	FString RewardHeroShardHeroId;
	FString DropMaterialId;
	int64 DropMaterialCount = 0;
	TArray<FHeroKillPreFixedSealDrop> DroppedSeals;
	/** 仅自动化测试使用：在事务写入奖励前人为注入失败以验证整笔回滚。 */
	bool bTestInjectMidTxFailure = false;
};

/** 终局结算返回结果。 */
struct HEROKILLDATA_API FHeroKillBattleSettlementResult
{
	FHeroKillStorageResult Storage;
	bool bAlreadySettled = false;
	bool bRewardsApplied = false;
	/** 模拟局被隔离跳过真人存档与局号写入时为 true。 */
	bool bSimulatedIsolated = false;
	TArray<int64> GrantedSealInstanceIds;
};

/**
 * V2 养成经济、唯一印实例、商店、B30 调试台与 BattleId 幂等结算服务。
 */
class HEROKILLDATA_API FHeroKillProgressionService
{
public:
	FHeroKillProgressionService(
		FHeroKillStorageService& InStorage,
		const FHeroKillProgressionConfig& InConfig,
		const FHeroKillGameDataSnapshot* InSnapshot = nullptr);

	/** 可选绑定静态数据快照，用于校验真实印/英雄/阵营引用。 */
	void SetStaticSnapshot(const FHeroKillGameDataSnapshot* InSnapshot);

	/** 查询当前钱包（Gold / Ingot / StarterGrantApplied）。 */
	FHeroKillStorageResult GetWallet(FHeroKillWalletState& OutWallet) const;

	/** 查询指定武将养成状态；不存在时返回 NotFound。 */
	FHeroKillStorageResult GetHeroRosterEntry(const FString& HeroId, FHeroKillHeroRosterEntry& OutEntry) const;

	/** 写入或解锁武将档案（供初始或测试夹具使用）。 */
	FHeroKillStorageResult UpsertHeroRosterEntry(const FHeroKillHeroRosterEntry& Entry);

	/** 查询指定材料数量。 */
	FHeroKillStorageResult GetMaterialQuantity(const FString& MaterialId, int64& OutQuantity) const;

	/** 列出背包中所有唯一印实例。 */
	FHeroKillStorageResult ListSealInventory(TArray<FHeroKillSealInstanceRecord>& OutSeals) const;

	/** 查询指定武将已装备的印槽列表（按类别与槽位号排序）。 */
	FHeroKillStorageResult GetHeroEquippedSlots(const FString& HeroId, TArray<FHeroKillSealSlot>& OutSlots, TArray<int64>& OutInstanceIds) const;

	/** 英雄升级（2..35 金币，36..50 元宝，余额不足零变更）。 */
	FHeroKillStorageResult UpgradeHeroLevel(const FString& HeroId);

	/** 英雄升星（按阵营消耗升星材料与金币）。 */
	FHeroKillStorageResult UpgradeHeroStar(const FString& HeroId, const FString& Faction);

	/** 辅印升级（2..35 金币，36..50 元宝，且不得超过已装配武将等级）。 */
	FHeroKillStorageResult UpgradeSupportSealLevel(int64 SealInstanceId);

	/** 装备唯一印实例到指定武将槽位；正常模式替换原槽位时原子扣元宝拆印费。 */
	FHeroKillStorageResult EquipSealToHero(
		const FString& HeroId,
		EHeroKillSealCategory Category,
		int32 SlotIndex,
		int64 SealInstanceId,
		const FHeroKillGameDataSnapshot& Snapshot,
		bool bFreeDebugReplace = false);

	/** 从指定武将槽位卸下宝具；正常模式按星级收元宝拆印费，B30 调试免费。 */
	FHeroKillStorageResult DetachSealFromHero(
		const FString& HeroId,
		EHeroKillSealCategory Category,
		int32 SlotIndex,
		bool bFreeDebugDetach = false);

	/** 宝具商店直购（1～3 星金币，4～5 星元宝），发放唯一 SealInstanceId 入库。 */
	FHeroKillStorageResult PurchaseSealFromShop(
		const FString& ItemId,
		int64& OutSealInstanceId);

	/** 电脑虚拟配装校验（复用 Core 正式单将规则，绝不占用真人背包库存）。 */
	static FHeroKillLoadoutValidationReport ValidateAiVirtualLoadout(
		const FString& HeroId,
		int32 HeroStar,
		int32 HeroLevel,
		const TArray<FHeroKillSealSlot>& Slots,
		const FHeroKillGameDataSnapshot& Snapshot);

	/** B30 调试：免费调整武将星级与等级，降星降级时自动免费卸下越界或超等级辅印。 */
	FHeroKillStorageResult DebugSetHeroStarAndLevel(
		const FString& HeroId,
		int32 NewStar,
		int32 NewLevel,
		TArray<int64>& OutAutoDetachedSealInstanceIds);

	/** B30 调试：免费增减金币与元宝。 */
	FHeroKillStorageResult DebugGrantCurrency(int64 GoldDelta, int64 IngotDelta);

	/** B30 调试：免费发放材料。 */
	FHeroKillStorageResult DebugGrantMaterial(const FString& MaterialId, int64 Delta);

	/** B30 调试：免费发放唯一印实例。 */
	FHeroKillStorageResult DebugGrantSeal(
		const FString& SealId,
		EHeroKillSealCategory Category,
		int32 Star,
		int32 Level,
		int64& OutSealInstanceId);

	/** B30 调试：二次确认后重置全部养成数据。 */
	FHeroKillStorageResult DebugResetAllProgression(bool bConfirmed);

	/** 唯一终局结算入口：按 BattleId 在单事务内幂等写入四表并同步发放奖励；模拟局隔离不写真人存档。 */
	FHeroKillBattleSettlementResult SettleAndRecordBattleOutcome(const FHeroKillBattleSettlementRequest& Request);

	/** 对局外确定性预固定奖励生成（基于 Hash(BattleId, BattleSeed) 与战力差档位，零消耗局内三路随机流）。 */
	static bool ComputeDeterministicBattleReward(
		int64 BattleId,
		int64 BattleSeed,
		int32 PowerDiff,
		const FString& RewardHeroId,
		const FHeroKillProgressionConfig& InConfig,
		FHeroKillBattleSettlementRequest& InOutRequest,
		FString& OutError);

private:
	FHeroKillStorageService& Storage;
	const FHeroKillProgressionConfig& Config;
	const FHeroKillGameDataSnapshot* StaticSnapshot = nullptr;
};
