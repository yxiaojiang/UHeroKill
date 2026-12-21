// 版权与工程归属：HeroKill
// 职责：声明拼点、攻心、舍身等主动交互的启动与响应续体。
// 依赖：HeroKillEventTypes.h。
// 生命周期边界：静态入口；暗牌在双方封存前不公开。

#pragma once

#include "CoreMinimal.h"
#include "Events/HeroKillEventTypes.h"

class FHeroKillBattle;
struct FHeroKillCardDefinition;
struct FHeroKillSkillDefinition;
struct FHeroKillSkillInstance;

/**
 * 主动交互技结算器（Step 28B）。
 * 职责：暗拼点双方各自封存后同时揭示；攻心先猜花色再亮牌并暂驻结算区；舍身摸牌直接分配给合法存活目标。
 * 依赖：FHeroKillBattle。
 * 生命周期边界：无状态。
 */
class HEROKILLCORE_API FHeroKillSkillInteraction
{
public:
	/** 判断技能是否为主动交互技。 */
	static bool IsInteractionSkill(const FHeroKillSkillDefinition& Def);

	/**
	 * 提交主动交互技。
	 * 参数：Battle、Instance、Def、TargetSeat、OutError。
	 * 返回值：已挂起等待交互返回 true。
	 */
	static bool TryCommit(
		FHeroKillBattle& Battle,
		const FHeroKillSkillInstance& Instance,
		const FHeroKillSkillDefinition& Def,
		int32 TargetSeat,
		FString& OutError);

	/**
	 * 掉血后启动舍身分配：摸 2*LostHp 张牌进入结算区，不进入发动者手牌。
	 * 参数：Battle、ActorSeat、LostHp、OutError。
	 * 返回值：已挂起分配请求返回 true。
	 */
	static bool TryBeginSheshen(FHeroKillBattle& Battle, int32 ActorSeat, int32 LostHp, FString& OutError);

	static bool ContinueAfterPindian(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError);
	static bool ContinueAfterGongxin(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError);
	static bool ResumeGongxinAfterDamage(FHeroKillBattle& Battle, FString& OutError);
	static bool ContinueAfterSheshen(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError);
	static bool ContinueAfterSkillOrder(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError);

	/**
	 * 非延时锦囊结算前，仅给使用者触发妙计。
	 * 参数：Battle、Seat 为使用者、EventId 为本次根事件号。
	 */
	static void TriggerNativeMiaojiBeforeTrick(FHeroKillBattle& Battle, int32 Seat, uint64 EventId);

	/**
	 * 统一按生效牌定义与来源分类，在非延时锦囊结算前给使用者触发妙计。
	 * 原生（含回合外无懈响应）与仿用触发；转化与延时锦囊不触发并复位本次妙计标志。
	 */
	static void TriggerMiaojiForTrickUsage(
		FHeroKillBattle& Battle,
		int32 Seat,
		const FHeroKillCardDefinition& EffectiveDef,
		EHeroKillUsageMode UsageMode,
		uint64 EventId);

	/**
	 * 主动用牌结清后写入本回合仿用记录。装备占位但禁止回溯前牌。
	 * 参数：Battle、Seat、CardId 为结清牌定义、bEquipment 表示装备占位。
	 */
	static void RecordSettledActivePlay(FHeroKillBattle& Battle, int32 Seat, const FString& CardId, bool bEquipment);
};
