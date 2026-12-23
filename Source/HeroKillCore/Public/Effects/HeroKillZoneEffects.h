// 版权与工程归属：HeroKill
// 职责：声明指定座位摸牌、按区域弃置一张牌，以及保持实体 ID 的转移。
// 依赖：对局里的摸牌、弃牌和唯一移牌入口。不另写移牌。
// 生命周期边界：无自己的牌库。失败时不改牌。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillRuntimeCards.h"
#include "Decks/HeroKillCardZoneManager.h"

class FHeroKillBattle;

/**
 * 区域效果。
 * 职责：复用已有摸牌缺牌报告和弃牌入口，只处理手牌、装备和判定这三类合法来源。
 * 依赖：FHeroKillBattle。
 * 生命周期边界：静态入口。
 */
class HEROKILLCORE_API FHeroKillZoneEffects
{
private:
	friend class FHeroKillTrickPlay;
	friend class FHeroKillDelayedPlay;
	friend class FHeroKillCardPlayDispatcher;
	friend class FHeroKillSkillEffects;
	friend class FHeroKillSkillExecutor;
	friend class FHeroKillVirtualCardConvert;
	friend class FHeroKillBattleTestAccessor;
	friend class FHeroKillOfficialTrickPlay;

	/**
	 * 内部摸牌入口（仅限活动事件续体与测试夹具调用，严禁作为外部顶层命令绕过行动闸门）。
	 * 参数：Seat - 收牌座位；Count - 张数，必须大于 0；BatchEventId - 写入移牌记录。
	 * 返回值：原样带回 DrawCards 的缺牌码和实得列表。其他座位的手牌不会被这次调用改写。
	 */
	static FHeroKillDrawResult TryDrawForSeat(FHeroKillBattle& Battle, int32 Seat, int32 Count, uint64 BatchEventId);

	/**
	 * 内部弃置一张牌入口（仅限活动事件续体与测试夹具调用，严禁作为外部顶层命令绕过行动闸门）。
	 * 参数：Zone - 只接受手牌、装备或判定三区；EntityCardId - 必须正落在该区。
	 * 返回值：空区域或非法区域直接拒绝，弃牌堆不变。成功则该实体牌进入弃牌堆。
	 */
	static bool TryDiscardOne(
		FHeroKillBattle& Battle,
		int32 Seat,
		EHeroKillCardZone Zone,
		int32 EntityCardId,
		uint64 BatchEventId,
		FString& OutError);

	/**
	 * 内部转移一张牌入口（仅限活动事件续体与测试夹具调用，严禁作为外部顶层命令绕过行动闸门）。
	 * 参数：To - 操作者手牌或其他明确位置。
	 * 返回值：成功时实体牌 ID 不变。失败时牌仍在原处。
	 */
	static bool TryTransfer(FHeroKillBattle& Battle, int32 EntityCardId, const FHeroKillCardLocation& To, FString& OutError);
};
