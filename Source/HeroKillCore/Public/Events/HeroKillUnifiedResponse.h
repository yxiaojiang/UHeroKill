// 版权与工程归属：HeroKill
// 职责：把旧单牌 EntityCardId 适配为 0..N 底牌，并拒绝双重声明。
// 依赖：HeroKillEventTypes.h。
// 生命周期边界：无状态静态入口；失败时不改对局。

#pragma once

#include "CoreMinimal.h"
#include "Events/HeroKillEventTypes.h"

/**
 * 统一响应载荷适配器（Step 28B）。
 * 职责：保留 BattleId / RequestSeq / ResponderSeat / Kind；旧 EntityCardId 适配成一张底牌。
 * 依赖：FHeroKillResponse。
 * 生命周期边界：无状态。
 */
class HEROKILLCORE_API FHeroKillUnifiedResponse
{
public:
	/**
	 * 规范化响应底牌列表。
	 * 参数：InOutResponse - 调用方提交的响应，成功时写入适配后的底牌与单牌字段；OutError - 失败原因。
	 * 返回值：合法返回 true。同时填写 EntityCardId 与 BaseEntityCardIds 时返回 false。
	 */
	static bool Normalize(FHeroKillResponse& InOutResponse, FString& OutError);

	/**
	 * 读取规范化后的底牌列表。调用前应先 Normalize。
	 * 参数：Response - 已适配或待读取的响应。
	 * 返回值：有序底牌；Pass 类动作为空。
	 */
	static TArray<int32> GetBaseCards(const FHeroKillResponse& Response);
};
