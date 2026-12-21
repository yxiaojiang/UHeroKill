// 版权与工程归属：HeroKill
// 职责：声明 HeroKillData 本地 SQLiteCore 存储服务，集中管理建库、事务写入、锁重试、备份恢复与配装持久化。
// 依赖：UE Core、HeroKillGameDataTypes.h 与 HeroKillStorageTypes.h（不向公开头文件暴露 sqlite3）。
// 生命周期边界：非拷贝服务对象，析构时自动关闭数据库连接；测试环境通过 StorageRootDir 注入隔离目录。

#pragma once

#include "CoreMinimal.h"
#include "StaticData/HeroKillGameDataTypes.h"
#include "Storage/HeroKillStorageTypes.h"

/**
 * 本地 SQLiteCore 存储与故障恢复服务。
 * 职责：管理 %LOCALAPPDATA%\HeroKill\player.db、Logs\ 与 Backups\，单事务一次建齐 V1 全表并执行 L2 故障防护。
 */
class HEROKILLDATA_API FHeroKillStorageService
{
public:
	/** 当前程序支持的数据库结构版本号（单一真值源）。 */
	static constexpr int32 SupportedSchemaVersion = 2;

	FHeroKillStorageService();
	~FHeroKillStorageService();

	FHeroKillStorageService(const FHeroKillStorageService&) = delete;
	FHeroKillStorageService& operator=(const FHeroKillStorageService&) = delete;

	/**
	 * 解析存储路径并打开或初始化 V1 数据库。
	 * 若主库损坏则保留损坏现场并尝试从 Backups\ 有效备份恢复；若发现高于当前版本的库则拒绝写入。
	 * 参数：InOptions - 路径与锁退避配置。
	 * 返回值：操作结果（含错误码、路径、是否恢复与保留的损坏文件路径）。
	 */
	FHeroKillStorageResult OpenOrInitialize(const FHeroKillStorageOptions& InOptions = FHeroKillStorageOptions());

	/** 安全关闭当前打开的数据库连接（幂等）。 */
	void Close();

	/** 返回当前数据库连接是否处于打开可用状态。 */
	bool IsOpen() const;

	/** 返回当前解析后的根目录、主库、日志与备份路径集合。 */
	const FHeroKillStoragePaths& GetPaths() const;

	/** 查询当前数据库的 V1 表清单、版本与核心表条目计数。 */
	FHeroKillStorageResult GetSnapshotInfo(FHeroKillStorageSnapshotInfo& OutInfo);

	/**
	 * 在单一事务内原子保存配装主记录及全部印槽明细（支持重试退避与失败回滚）。
	 * 参数：Loadout - 待保存配装（只读，失败时内存中的未保存编辑完全保留）。
	 * 返回值：保存结果（含锁冲突重试次数与明确失败路径原因）。
	 */
	FHeroKillStorageResult SaveLoadout(const FHeroKillSavedLoadout& Loadout);

	/**
	 * 读取指定配装方案并保留全部已存槽位；若提供静态数据快照则同步产出逐槽失效定位报告。
	 * 参数：
	 *   LoadoutId - 配装主键 ID；
	 *   OptionalSnapshot - 可选静态快照（非空时重校验英雄、印、等级、互斥与孤儿诊断）；
	 *   OutLoadout - 输出完整已存配装（即使含失效槽位也原样保留供用户修复）；
	 *   OutValidation - 输出逐槽失效报告。
	 * 返回值：读取状态结果（未找到返回 NotFound）。
	 */
	FHeroKillStorageResult LoadLoadout(
		int64 LoadoutId,
		const FHeroKillGameDataSnapshot* OptionalSnapshot,
		FHeroKillSavedLoadout& OutLoadout,
		FHeroKillLoadoutValidationReport& OutValidation);

	/** 列出全部已保存配装方案（按 LoadoutId 升序）。 */
	FHeroKillStorageResult ListLoadouts(TArray<FHeroKillSavedLoadout>& OutLoadouts);

	/** 在事务内删除指定配装及其印槽明细。 */
	FHeroKillStorageResult DeleteLoadout(int64 LoadoutId);

	/** 保存一项键值配置至 GameSettings 表。 */
	FHeroKillStorageResult SaveSetting(const FString& Key, const FString& Value);

	/** 从 GameSettings 表读取指定键值配置。 */
	FHeroKillStorageResult LoadSetting(const FString& Key, FString& OutValue);

	/** 显式生成并校验一份最新一致性备份至 Backups\。 */
	FHeroKillStorageResult CreateVerifiedBackup();

	/**
	 * 在无有效备份可恢复且用户明确确认后，保留残留坏库并重新创建全新 V1 数据库。
	 * 严禁在未确认时自动覆盖高版本库。
	 */
	FHeroKillStorageResult ResetAndCreateFreshDatabase(const FHeroKillStorageOptions& InOptions = FHeroKillStorageOptions());

	/** 查询下一局可用 BattleId（取 MAX(BattleRecords.BattleId) + 1，空表返回 1）。 */
	FHeroKillStorageResult QueryNextBattleId(int64& OutNextBattleId);

	/** 按分类与零基槽位号编码为 LoadoutSeals 表内全局唯一的 SlotIndex。 */
	static int32 EncodeUnifiedSlotIndex(EHeroKillSealCategory Category, int32 CategorySlotIndex);

private:
	friend class FHeroKillProgressionService;

	const FHeroKillStorageOptions& GetOptions() const;
	int32 GetActiveSchemaVersion() const;

	struct FImpl;
	TUniquePtr<FImpl> Impl;
};
