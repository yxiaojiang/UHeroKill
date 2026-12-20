// 版权与工程归属：HeroKill
// 职责：声明持久化配装对照当前静态数据快照的校验器接口。
// 依赖：HeroKillStorageTypes.h 与 HeroKillGameDataTypes.h。
// 生命周期边界：全静态无状态校验接口，不修改数据库与快照，仅输出诊断报告。

#pragma once

#include "CoreMinimal.h"
#include "StaticData/HeroKillGameDataTypes.h"
#include "Storage/HeroKillStorageTypes.h"

/**
 * 配装方案静态数据重校验器。
 * 职责：读取已存方案后重新核对英雄、印定义、槽位容量、等级、互斥与同名策略，精确定位失效槽位。
 */
class HEROKILLDATA_API FHeroKillLoadoutValidator
{
public:
	/**
	 * 对照指定静态数据快照校验配装方案。
	 * 参数：
	 *   Loadout - 待校验的配装方案（只读，绝不删改其中槽位）；
	 *   Snapshot - 当前生效的静态数据只读快照；
	 *   bIncludeBindingDiagnostics - 为 true 且结构合法时额外生成孤儿辅印诊断。
	 * 返回值：完整的逐槽失效定位与绑定诊断报告。
	 */
	static FHeroKillLoadoutValidationReport ValidateAgainstSnapshot(
		const FHeroKillSavedLoadout& Loadout,
		const FHeroKillGameDataSnapshot& Snapshot,
		bool bIncludeBindingDiagnostics = true);
};
