// 版权与工程归属：HeroKill
// 职责：实现正式 12 种锦囊中群体响应（烽火狼烟/万箭齐发）、群体回复（休养生息）及五谷/借刀正式规则入口。
// 依赖：HeroKillBattle.h、HeroKillTrickPlay.h、HeroKillDamagePlay.h、HeroKillJudgment.h、HeroKillZoneEffects.h。
// 生命周期边界：纯静态无状态入口，续体状态全部寄存在 FHeroKillBattle::Trick，收尾后重置。

#pragma once

#include "CoreMinimal.h"
#include "Events/HeroKillEventTypes.h"

class FHeroKillBattle;

/**
 * 正式锦囊扩展结算入口。
 * 职责：承接烽火狼烟、万箭齐发、休养生息的完整结算，以及万箭齐发玉如意判定返回与群体锦囊伤害后恢复。
 * 依赖：FHeroKillBattle、FHeroKillTrickPlay。
 * 生命周期边界：全静态无状态函数，不持有任何对局指针。
 */
class HEROKILLCORE_API FHeroKillOfficialTrickPlay
{
public:
	/**
	 * 发动群体响应锦囊（烽火狼烟 / 万箭齐发）。
	 * 参数：
	 *   Battle - 当前对局；
	 *   TrickCardId - 行动方手牌中的实体锦囊 ID；
	 *   RequiredCardIds - 允许响应的牌种白名单（如 CARD_STRIKE 或 CARD_DODGE）；
	 *   bIsDodge - true 表示万箭齐发（支持玉如意零底牌判定），false 表示烽火狼烟；
	 *   DamageAmount - 未响应时造成的非杀伤害点数（正整数）；
	 *   OutError - 预检拒绝或运行失败原因。
	 * 返回值：成功挂起或完整结清返回 true，预检失败返回 false 且零副作用。
	 */
	static bool TryBeginAoeRespond(
		FHeroKillBattle& Battle,
		int32 TrickCardId,
		const TArray<FString>& RequiredCardIds,
		bool bIsDodge,
		int32 DamageAmount,
		FString& OutError);

	/**
	 * 发动休养生息（全场存活角色均满血时禁止使用）。
	 * 参数：
	 *   Battle - 当前对局；
	 *   TrickCardId - 行动方手牌中的实体锦囊 ID；
	 *   HealAmount - 每名未满血存活角色回复的体力点数（正整数）；
	 *   OutError - 预检拒绝或运行失败原因。
	 * 返回值：成功结算返回 true，全员满血或非法时返回 false 且零副作用。
	 */
	static bool TryExecuteRecuperate(
		FHeroKillBattle& Battle,
		int32 TrickCardId,
		int32 HealAmount,
		FString& OutError);

	/** 群体响应锦囊收到外部响应（Respond / Pass）后的续体推进。 */
	static bool ContinueAfterAoeResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError);

	/** 完成当前目标的无懈链；bCanceled 为最终奇数层，失败原因写入 OutError。 */
	static bool ContinueAoeAfterNullify(FHeroKillBattle& Battle, bool bCanceled, FString& OutError);
	/** 休养当前目标完成无懈后按结果回复并继续，失败原因写入 OutError。 */
	static bool ContinueRecuperateAfterNullify(FHeroKillBattle& Battle, bool bCanceled, FString& OutError);

	/** 群体响应锦囊中某个目标结算伤害/濒死结束后继续推进下一目标。 */
	static bool ContinueAoeAfterDamage(FHeroKillBattle& Battle, FString& OutError);

	/** 万箭齐发中目标通过玉如意零底牌判定返回后的续体恢复。 */
	static bool ContinueAoeAfterArmorJudge(FHeroKillBattle& Battle, uint8 JudgmentOutcome, FString& OutError);

private:
	/** 从当前游标推进至下一个合法目标，或全部完成后收尾弃置底牌。 */
	static bool AdvanceAoeCursorOrFinish(FHeroKillBattle& Battle, FString& OutError);
	/** 按游标处理休养目标，完成后收尾。 */
	static bool AdvanceRecuperate(FHeroKillBattle& Battle, FString& OutError);
};
