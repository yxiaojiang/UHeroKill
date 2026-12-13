// 版权与工程归属：HeroKill
// 职责：实现静态数据只读快照存储器的原子切换保护逻辑。
// 依赖：HeroKillGameDataStore.h。
// 生命周期边界：单线程同步切换，仅在整批校验成功后替换只读快照指针。

#include "StaticData/HeroKillGameDataStore.h"

FHeroKillDataLoadResult FHeroKillGameDataStore::ReloadBatch(
	const FString& GameDataRootDir,
	const FHeroKillDataBatchRequest& Request)
{
	FHeroKillDataLoadResult Result = FHeroKillGameDataLoader::LoadAndValidateBatch(GameDataRootDir, Request);

	// 原子切换保护：只有整批全部通过校验才替换当前生效快照；失败时旧快照保持完整可用
	if (Result.bSuccess && Result.Snapshot.IsValid())
	{
		ActiveSnapshot = Result.Snapshot;
	}

	return Result;
}

FHeroKillDataLoadResult FHeroKillGameDataStore::ReloadDefaultDemoBatch()
{
	return ReloadBatch(FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir(), FHeroKillDataBatchRequest());
}
