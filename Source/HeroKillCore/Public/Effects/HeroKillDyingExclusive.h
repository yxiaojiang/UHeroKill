// 版权与工程归属：HeroKill
// 职责：声明濒死专属动作：求药前诀别、轮到本人时谪仙、轮到指定座位时对射程内他人的鸩杀。
// 依赖：HeroKillEventTypes.h。
// 生命周期边界：由濒死流程调用；不按正式英雄 ID 分支。

#pragma once

#include "CoreMinimal.h"
#include "Events/HeroKillEventTypes.h"

class FHeroKillBattle;

/**
 * 濒死专属动作（Step 28B）。
 * 职责：按技能效果处理器识别诀别、谪仙与鸩杀，而不是硬编码英雄 ID。
 * 依赖：FHeroKillBattle。
 * 生命周期边界：无状态。
 */
class HEROKILLCORE_API FHeroKillDyingExclusive
{
public:
	/** 濒死开始后、正式求药前，若有诀别类技能则先询问。返回 true 表示已挂起。 */
	static bool TryAskFarewell(FHeroKillBattle& Battle, FString& OutError);

	/** 为当前求药询问补上谪仙、鸩杀等专属动作。 */
	static void AppendAskActions(const FHeroKillBattle& Battle, TArray<FString>& InOutActions);

	/** 将持有鸩杀且目标在射程内的敌方座位补入求药询问序。 */
	static void AppendPoisonAskSeats(FHeroKillBattle& Battle);

	/** 按回合归属者起逆时针重建合法求药询问序，鸩杀席插入其环形位置。 */
	static void BuildDyingAskOrder(FHeroKillBattle& Battle);

	static bool ContinueFarewell(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError);
	static bool TryHandleRescueAction(FHeroKillBattle& Battle, const FHeroKillResponse& Response, bool& bOutHandled, FString& OutError);

	/** 座位是否持有指定濒死效果。 */
	static bool SeatHasDyingEffect(const FHeroKillBattle& Battle, int32 Seat, const TCHAR* HandlerId);
};
