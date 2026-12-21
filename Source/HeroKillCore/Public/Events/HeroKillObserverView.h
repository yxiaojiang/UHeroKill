// 版权与工程归属：HeroKill
// 职责：按观察者过滤请求、可见结果与战报，禁止通过候选、日志或旧令牌还原他人暗牌。
// 依赖：HeroKillBattle.h。
// 生命周期边界：只读快照；不持有对局。

#pragma once

#include "CoreMinimal.h"
#include "Events/HeroKillEventTypes.h"

class FHeroKillBattle;

/**
 * 单个观察者可见的座位摘要。
 * 职责：公开体力、存活、装备与手牌数；仅本人可见手牌实体号。
 * 依赖：无。
 * 生命周期边界：查询返回值。
 */
struct HEROKILLCORE_API FHeroKillObserverSeatView
{
	int32 Seat = -1;
	bool bAlive = false;
	int32 Hp = 0;
	int32 HandCount = 0;
	TArray<int32> VisibleHandCardIds;
	TArray<int32> EquipmentCardIds;
	TArray<int32> JudgmentCardIds;
};

/**
 * 单个观察者可见的对局视图。
 * 职责：过滤当前请求、亮牌池、拼点揭示结果与脱敏战报。
 * 依赖：FHeroKillDecisionRequest、FHeroKillObserverSeatView。
 * 生命周期边界：查询返回值。
 */
struct HEROKILLCORE_API FHeroKillObserverView
{
	int32 ObserverSeat = -1;
	TArray<FHeroKillObserverSeatView> Seats;
	FHeroKillDecisionRequest VisibleRequest;
	TArray<int32> PublicPoolCardIds;
	TArray<int32> RevealedPindianCardIds;
	TArray<FString> VisibleLog;
	int32 GongxinSettlementCardId = 0;
};

/**
 * 观察者脱敏视图构造器（Step 28B）。
 * 职责：为指定观察者生成请求、座位与战报的可见子集。
 * 依赖：FHeroKillBattle。
 * 生命周期边界：无状态静态入口。
 */
class HEROKILLCORE_API FHeroKillObserverViews
{
public:
	/**
	 * 构造指定观察者的脱敏视图。
	 * 参数：Battle - 当前对局；ObserverSeat - 观察者座位。
	 * 返回值：过滤后的视图。非法座位返回空视图。
	 */
	static FHeroKillObserverView Build(const FHeroKillBattle& Battle, int32 ObserverSeat);

	/**
	 * 检查视图是否泄露了观察者不应看到的暗牌实体号。
	 * 参数：Battle、View。
	 * 返回值：未泄露返回 true。
	 */
	static bool VerifyNoHiddenLeak(const FHeroKillBattle& Battle, const FHeroKillObserverView& View, FString& OutError);
};
