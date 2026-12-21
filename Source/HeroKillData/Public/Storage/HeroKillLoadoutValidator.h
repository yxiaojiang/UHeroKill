// 版权与工程归属：HeroKill
// 职责：声明持久化配装对照当前静态数据快照的校验器接口。
// 依赖：HeroKillStorageTypes.h、HeroKillGameDataTypes.h 与 HeroKillCore 单将配装校验。
// 生命周期边界：全静态无状态校验接口，不修改数据库与快照，仅输出诊断报告。

#pragma once

#include "CoreMinimal.h"
#include "Seals/HeroKillSingleHeroLoadout.h"
#include "StaticData/HeroKillGameDataTypes.h"
#include "Storage/HeroKillStorageTypes.h"

/**
 * 配装方案静态数据重校验器。
 * 职责：复用 HeroKillCore 的 FHeroKillSingleHeroLoadoutValidator，统一演示与正式双模式单将配装校验。
 */
class HEROKILLDATA_API FHeroKillLoadoutValidator
{
public:
	/**
	 * 对照指定静态数据快照校验演示模式配装方案（兼容 S26 持久化回读）。
	 */
	static FHeroKillLoadoutValidationReport ValidateAgainstSnapshot(
		const FHeroKillSavedLoadout& Loadout,
		const FHeroKillGameDataSnapshot& Snapshot,
		bool bIncludeBindingDiagnostics = true);

	/**
	 * 对照指定静态数据快照校验单将配装方案（支持 Official / Demo 双模式，不创建虚构双人局）。
	 */
	static FHeroKillLoadoutValidationReport ValidateSingleHero(
		EHeroKillLoadoutMode Mode,
		const FString& HeroId,
		int32 HeroStar,
		int32 HeroLevel,
		const TArray<FHeroKillSealSlot>& Slots,
		const FHeroKillGameDataSnapshot& Snapshot,
		bool bIncludeBindingDiagnostics = true);
};
