// 版权与工程归属：HeroKill
// 职责：描述可保存的印槽选择、装配错误和辅印绑定诊断。
// 依赖：印静态定义与 UE Core。
// 生命周期边界：选择可随方案保存，诊断由当前对局状态实时生成。

#pragma once

#include "Seals/HeroKillSealDefinition.h"

/** 方案中的印槽选择，主槽和辅槽各自从零编号；空印 ID 表示卸下对应槽位。 */
struct HEROKILLCORE_API FHeroKillSealSlot
{
	EHeroKillSealCategory Category = EHeroKillSealCategory::Main;
	int32 SlotIndex = 0;
	FString SealId;
	int32 Level = 1;
};

/** 装配失败时定位请求槽和发生冲突的另一槽，无冲突槽时可为空。 */
struct HEROKILLCORE_API FHeroKillSealSlotError
{
	FHeroKillSealSlot Slot;
	TOptional<FHeroKillSealSlot> ConflictingSlot;
	FString Reason;
};

/** 一个合法但暂未匹配有效技能的辅印修正；由对局按当前有效来源重新生成。 */
struct HEROKILLCORE_API FHeroKillSealBindingDiagnostic
{
	int32 OwnerSeat = INDEX_NONE;
	FHeroKillSealSlot Slot;
	FString ModifierId;
	FString Target;
	FString Reason = TEXT("Inactive: TargetSkillMissing");
};
