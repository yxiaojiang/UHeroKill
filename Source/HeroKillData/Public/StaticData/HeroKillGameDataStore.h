// 版权与工程归属：HeroKill
// 职责：声明只读静态数据快照存储器，提供「整批通过才原子替换、任一失败保留旧快照零污染」的切换保护。
// 依赖：HeroKillGameDataLoader.h、HeroKillGameDataTypes.h。
// 生命周期边界：由上层子系统或测试夹具持有实例，内部仅保存不可变 const 快照共享指针。

#pragma once

#include "CoreMinimal.h"
#include "StaticData/HeroKillGameDataLoader.h"

/**
 * 静态数据只读快照原子存储器。
 * 职责：封装当前生效快照的原子切换；重载失败时原生效快照保持完整可用且指针不变。
 */
class HEROKILLDATA_API FHeroKillGameDataStore
{
public:
	/**
	 * 从指定 GameData 根目录整批加载并原子切换生效快照。
	 * 参数：
	 *   GameDataRootDir - GameData 根目录（生产环境传默认目录，测试环境可传隔离临时目录）；
	 *   Request - 待加载的规则、卡牌与牌表相对路径集合。
	 * 返回值：本次加载与校验结果；若失败，原有 ActiveSnapshot 保持不变。
	 */
	FHeroKillDataLoadResult ReloadBatch(
		const FString& GameDataRootDir,
		const FHeroKillDataBatchRequest& Request);

	/**
	 * 使用工程默认 GameData 根目录与默认最小演示批次执行加载与原子切换。
	 * 返回值：本次加载与校验结果。
	 */
	FHeroKillDataLoadResult ReloadDefaultDemoBatch();

	/** 返回当前生效的只读数据快照（尚未成功加载过时返回空指针）。 */
	TSharedPtr<const FHeroKillGameDataSnapshot> GetActiveSnapshot() const { return ActiveSnapshot; }

	/** 返回当前是否已持有有效的只读数据快照。 */
	bool HasActiveSnapshot() const { return ActiveSnapshot.IsValid(); }

private:
	/** 当前生效的不可变只读数据快照，仅在整批校验全绿后整体替换。 */
	TSharedPtr<const FHeroKillGameDataSnapshot> ActiveSnapshot;
};
