// 版权与工程归属：HeroKill
// 职责：声明唯一移牌写点在真实改区前使用的逻辑事实、弃置来源与装备来源预检辅助函数。
// 依赖：HKCardMoveWritePoint.h。
// 生命周期边界：仅供 Kernel 写点实现单元内部调用，热路径零 UObject、零浮点、零 I/O。

#pragma once

#include "Kernel/HKCardMoveWritePoint.h"

namespace HKCardMoveWriteInternal
{
	FHKSourceRegistrationSpec NormalizeEquipSpec(
		const FHKSourceRegistrationSpec& RawSpec,
		int32 EntityCardId,
		const FHeroKillCardLocation& ToLocation);

	bool PrecheckLogicalCardAndDiscardSources(
		const FHKCardMoveWriteInput& Input,
		FString& OutError);

	bool PrecheckEquipmentSourceSync(
		const FHKSourceRegistry& Registry,
		const TMap<int32, uint64>& EquipEntityToSourceId,
		const FHKCardMoveWriteInput& Input,
		FString& OutError);
}
