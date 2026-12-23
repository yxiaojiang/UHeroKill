// 版权与工程归属：HeroKill
// 职责：提供数据驱动的统一正式出牌派发入口（FHeroKillCardPlayDispatcher::TryPlayCard）及脱敏目标选牌续体推进。
// 依赖：HeroKillBattle.h 与各基础结算模块（攻防、回复、锦囊、装备、判定、区域效果）。不依赖 HeroKillData。
// 生命周期边界：纯静态入口；按局内深拷贝的 CardsById 派发，失败时保证对局零变更或按异常规则封口。

#pragma once

#include "CoreMinimal.h"
#include "Events/HeroKillEventTypes.h"

class FHeroKillBattle;

/**
 * 数据驱动的统一正式出牌派发器（19B）。
 * 职责：根据局内实体牌绑定的 FHeroKillCardDefinition，统一校验出牌时机、目标数量、距离、限次与效果参数，
 *       并派发至对应的正式结算路径（攻防、回血、摸牌、脱敏选牌弃置/转移、延时/即时判定与装备替换）。
 * 依赖：FHeroKillBattle 及各 Effects 结算类。
 * 生命周期边界：无状态静态工具类。
 */
class HEROKILLCORE_API FHeroKillCardPlayDispatcher
{
public:
	/**
	 * 统一正式出牌入口。
	 * 参数：
	 *   Battle - 当前对局；
	 *   Seat - 出牌座位（必须为当前行动方且处于 Play 阶段）；
	 *   EntityCardId - 手牌中的实体牌 ID；
	 *   TargetSeats - 目标座位列表（无目标牌传空数组）；
	 *   OutError - 失败时的中文原因。
	 * 返回值：派发并完成结算或成功挂起等待响应返回 true；预检拒绝返回 false 且局面零变更。
	 */
	static bool TryPlayCard(
		FHeroKillBattle& Battle,
		int32 Seat,
		int32 EntityCardId,
		const TArray<int32>& TargetSeats,
		FString& OutError);

private:
	friend class FHeroKillBattle;
	friend class FHeroKillTrickPlay;

	/** 在无懈链结束后按当前牌区重建脱敏选牌请求；失败原因写入 OutError。 */
	static bool BeginTargetSelection(FHeroKillBattle& Battle, FString& OutError);

	/**
	 * 目标选牌响应（SelectTargetCard）预检通过后的内部续体推进入口（仅限 FHeroKillBattle::TrySubmitResponse 调用）。
	 */
	static bool ContinueAfterSelectResponse(
		FHeroKillBattle& Battle,
		const FHeroKillResponse& Response,
		FString& OutError);
};
