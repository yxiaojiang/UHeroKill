// 版权与工程归属：HeroKill
// 职责：在唯一移牌入口成功提交后，按持有者输出空手事实并按排除原因决定是否触发强运。
// 依赖：HeroKillS28BTypes.h。
// 生命周期边界：失败批次不写事实、不触发。

#pragma once

#include "CoreMinimal.h"
#include "Events/HeroKillS28BTypes.h"

class FHeroKillBattle;
struct FHeroKillCardMoveBatchRequest;
struct FHeroKillCardMoveResult;

/**
 * 整批移牌空手事实处理器（Step 28B）。
 * 职责：记录手牌由正变零，排除正常弃牌阶段、死亡清区、睿德换牌与疏财送空，并在未排除时按批次触发强运摸 2。
 * 依赖：FHeroKillBattle。
 * 生命周期边界：无状态静态入口。
 */
class HEROKILLCORE_API FHeroKillHandEmptyFacts
{
public:
	/**
	 * 根据移牌前后手牌数收集空手事实。
	 * 参数：Battle - 对局；Request - 本批次请求；HandCountsBefore - 移牌前各座手牌数；OutFacts - 输出事实。
	 */
	static void Collect(
		const FHeroKillBattle& Battle,
		const FHeroKillCardMoveBatchRequest& Request,
		const TArray<int32>& HandCountsBefore,
		TArray<FHeroKillHandEmptyFact>& OutFacts);

	/**
	 * 将事实写入对局，并对未排除且持有强运类技能的座位摸 2。
	 * 参数：Battle - 对局；Facts - 本批次事实；OutError - 摸牌失败原因。
	 * 返回值：处理完成返回 true。
	 */
	static bool Dispatch(FHeroKillBattle& Battle, const TArray<FHeroKillHandEmptyFact>& Facts, FString& OutError);

	/** 判断原因标签是否属于强运排除项。 */
	static bool IsExcludedReason(const FString& ReasonTag, FString& OutExcludeReason);
};
