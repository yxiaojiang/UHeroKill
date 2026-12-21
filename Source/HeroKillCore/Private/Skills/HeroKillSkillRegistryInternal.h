// 版权与工程归属：HeroKill
// 职责：声明技能注册表拆分编译单元共用的内部纯函数（来源类别名、实时锚点校验与目标规则校验）。
// 依赖：HeroKillSkillRegistry.h 与 HeroKillBattle.h。
// 生命周期边界：仅限 Source/HeroKillCore/Private/Skills/ 内部包含，严禁对外模块暴露。

#pragma once

#include "CoreMinimal.h"
#include "Skills/HeroKillSkillRegistry.h"

class FHeroKillBattle;
struct FHeroKillPlayerState;

namespace HeroKillSkillRegistryInternal
{
	/** 将来源枚举转换为用于稳定排序键的类别名。 */
	inline FString CategoryNameOf(EHeroKillSkillInstanceSource Source)
	{
		switch (Source)
		{
		case EHeroKillSkillInstanceSource::Innate: return TEXT("Innate");
		case EHeroKillSkillInstanceSource::MainSeal: return TEXT("MainSeal");
		case EHeroKillSkillInstanceSource::Equipment: return TEXT("Equipment");
		case EHeroKillSkillInstanceSource::Temporary: return TEXT("Temporary");
		default: return TEXT("Unknown");
		}
	}

	/** 校验单个来源锚点在实时对局中是否仍在位。 */
	bool IsSingleAnchorPresent(
		const FHeroKillBattle& Battle,
		int32 OwnerSeat,
		EHeroKillSkillInstanceSource Source,
		const FString& DefId,
		int32 BoundEntityCardId,
		const FString& BoundStatusId,
		uint64 BoundMainSealId,
		const FHeroKillPlayerState& Owner);

	/** 校验来源锚点在实时对局中是否仍在位（兼容合并贡献者集合）。 */
	bool IsSourceAnchoredAndPresent(
		const FHeroKillBattle& Battle,
		const FHeroKillSkillInstance& Instance,
		const FHeroKillPlayerState& Owner,
		int32 IgnoredEquipmentId = 0);

	/** 校验目标规则与实时目标存活状态（支持 2～7 人动态座位数）。 */
	bool ValidateTargetRule(
		const FHeroKillBattle& Battle,
		int32 OwnerSeat,
		const FHeroKillSkillDefinition& Def,
		const FHeroKillSkillRecheckContext& Context,
		FString& OutSkipReason);
}
