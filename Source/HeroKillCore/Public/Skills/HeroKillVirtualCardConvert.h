// 版权与工程归属：HeroKill
// 职责：声明转化技（EFF_VIRTUAL_CARD_CONVERT）的 0..N 底牌校验（花色/颜色/类型/区域）、虚拟牌构造与目标牌结算入口。
// 依赖：UE Core、FHeroKillSkillDefinition、FHeroKillProbModifier。不依赖 HeroKillData。
// 生命周期边界：纯静态无状态工具类；预检全程只读零变更，正式提交后将底牌锁入结算区并按目标牌定义收尾。

#pragma once

#include "CoreMinimal.h"
#include "Probability/HeroKillProbPipeline.h"
#include "Skills/HeroKillSkillDefinition.h"

class FHeroKillBattle;
struct FHeroKillSkillInstance;

/**
 * 转化技虚拟牌校验与结算器（Step 21）。
 * 职责：
 *   1. 识别包含 EFF_VIRTUAL_CARD_CONVERT 的转化技能并解析底牌区域、花色、类型与目标牌定义约束；
 *   2. 在设置意图与正式提交前只读预检 0..N 张底牌及目标牌使用前提，非法组合直接拒绝且局面零变更；
 *   3. 正式提交时构造 FHeroKillVirtualCard、将 0..N 底牌锁入结算区并按目标牌定义完成或挂起结算。
 * 依赖：FHeroKillBattle（友元）、FHeroKillVirtualCard、FHeroKillEquipmentPlay、FHeroKillSkillAuras。
 * 生命周期边界：无状态静态入口。
 */
class HEROKILLCORE_API FHeroKillVirtualCardConvert
{
public:
	/**
	 * 判断技能定义是否为转化技（主效果或效果列表中包含 EFF_VIRTUAL_CARD_CONVERT）。
	 * 参数：Def - 技能定义。
	 * 返回值：包含 EFF_VIRTUAL_CARD_CONVERT 返回 true。
	 */
	static bool IsConversionSkill(const FHeroKillSkillDefinition& Def);

	/**
	 * 判断转化技是否允许从装备区选取底牌（AllowedSourceZones 参数含 Equipment）。
	 * 参数：Def - 技能定义。
	 * 返回值：允许从装备区选底牌返回 true，否则仅允许手牌区。
	 */
	static bool AllowsEquipmentSourceZone(const FHeroKillSkillDefinition& Def);

	/**
	 * 只读预检转化技的 0..N 张来源底牌约束（数量、去重、区域、颜色、花色、卡牌类型）及目标牌使用前提。
	 * 参数：
	 *   Battle - 当前对局；
	 *   OwnerSeat - 技能持有者座位；
	 *   Def - 转化技定义；
	 *   BaseEntityCardIds - 所选 0..N 张来源底牌实体 ID；
	 *   TargetSeat - 拟作用的目标座位（无目标填 -1）；
	 *   OutError - 拒绝时的中文原因。
	 * 返回值：全部合法返回 true；失败时返回 false 且对局零变更。
	 */
	static bool ValidatePrecheck(
		const FHeroKillBattle& Battle,
		int32 OwnerSeat,
		const FHeroKillSkillDefinition& Def,
		const TArray<int32>& BaseEntityCardIds,
		int32 TargetSeat,
		FString& OutError);

	/**
	 * 响应窗口只读预检：核验转化来源、底牌区域与张数，不套用主动出牌阶段的时机、距离与限次。
	 * 参数：Battle、OwnerSeat、Def、BaseEntityCardIds、OutTreatedAsCardId - 推导出的视为牌；OutError。
	 * 返回值：响应转化合法返回 true；失败时对局零变更。
	 */
	static bool ValidateResponsePrecheck(
		const FHeroKillBattle& Battle,
		int32 OwnerSeat,
		const FHeroKillSkillDefinition& Def,
		const TArray<int32>& BaseEntityCardIds,
		FString& OutTreatedAsCardId,
		FString& OutError);

private:
	friend class FHeroKillSkillExecutor;

	/**
	 * 正式提交主动转化技：分配根事件帧、构造 FHeroKillVirtualCard、锁底牌入结算区、计次判定并按目标牌定义结算。
	 * 仅限 FHeroKillSkillExecutor::TryCommitActiveSkill 调用。
	 */
	static bool TryCommitConversion(
		FHeroKillBattle& Battle,
		const FHeroKillSkillInstance& Instance,
		const FHeroKillSkillDefinition& Def,
		const TArray<int32>& BaseEntityCardIds,
		int32 TargetSeat,
		const TArray<FHeroKillProbModifier>& Modifiers,
		FString& OutError);
};
