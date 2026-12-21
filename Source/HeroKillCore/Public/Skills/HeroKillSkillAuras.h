// 版权与工程归属：HeroKill
// 职责：声明被动光环持续修正的实时汇总接口（距离、攻击范围、手牌上限、出牌次数与增减伤），支持禁用即时失效与恢复不重复叠加。
// 依赖：UE Core。不维护任何持久化修正缓存，每次查询均按实时注册表与牌区状态推导。
// 生命周期边界：纯静态无状态工具类；不持有对局引用，不修改对局状态。

#pragma once

#include "CoreMinimal.h"

class FHeroKillBattle;

/**
 * 单个座位的实时被动光环修正汇总结果（Step 21）。
 * 职责：承载由该座位当前全部有效、未禁用且来源在位的被动光环技能实时汇总出的数值增量。
 * 依赖：无。
 * 生命周期边界：单次实时推导的轻量值类型，不缓存于对局或玩家状态中。
 */
struct HEROKILLCORE_API FHeroKillSkillAuraSummary
{
	/** 攻击范围增量（正数扩大攻击范围）。 */
	int32 AttackRangeDelta = 0;

	/** 进攻距离修正增量（负数拉近距离，如 -1）。 */
	int32 OffensiveDistanceDelta = 0;

	/** 防御距离修正增量（正数推远距离，如 +1）。 */
	int32 DefensiveDistanceDelta = 0;

	/** 手牌上限增量（正数提高上限，负数降低上限，最终上限不低于 0）。 */
	int32 HandLimitDelta = 0;

	/** 每回合基础进攻牌（杀）使用次数上限增量（仅当牌定义存在正上限时叠加）。 */
	int32 StrikeLimitDelta = 0;

	/** 造成伤害时的来源侧增减伤增量（正数增伤，负数减伤）。 */
	int32 DealDamageDelta = 0;

	/** 受到伤害时的目标侧增减伤增量（正数易伤，负数减伤）。 */
	int32 TakeDamageDelta = 0;

	/** 本座位的杀是否忽略目标防具来源。 */
	bool bIgnoreArmor = false;

	/** Step 28B：是否解除主动出杀次数限制。 */
	bool bUnlimitedStrike = false;
};

/**
 * 被动光环持续修正实时汇总器（Step 21）。
 * 职责：实时遍历指定座位全部有效被动技能实例（检查存活、启用、未禁用、来源锚点在位与合并贡献者有效性），
 *       汇总距离、手牌上限、出牌次数与增减伤修正，确保禁用时立即撤销、恢复时仅重新生效一次且绝不重影叠加。
 * 依赖：FHeroKillBattle、FHeroKillSkillRegistry。
 * 生命周期边界：无状态静态入口，全程只读。
 */
class HEROKILLCORE_API FHeroKillSkillAuras
{
public:
	/**
	 * 实时推导指定座位当前生效的被动光环修正汇总。
	 * 参数：Battle - 当前对局；Seat - 目标座位（0 或 1）；IgnoredEquipmentId - 本次结算忽略的装备实体 ID，0 表示全量。
	 * 返回值：实时汇总后的各项数值增量；座位无效、已死亡或无有效被动光环时各项均为 0。
	 */
	static FHeroKillSkillAuraSummary DeriveSeatAura(const FHeroKillBattle& Battle, int32 Seat, int32 IgnoredEquipmentId = 0);

	/**
	 * 在模拟支付视图下汇总光环：IgnoredEquipmentIds 中的装备视为已离区。
	 */
	static FHeroKillSkillAuraSummary DeriveSeatAuraIgnoring(
		const FHeroKillBattle& Battle,
		int32 Seat,
		const TArray<int32>& IgnoredEquipmentIds);

	/**
	 * 结合实时被动光环计算指定座位本回合有效的基础进攻牌（杀）次数上限。
	 * 参数：Battle - 当前对局；Seat - 出牌座位；BaseLimitPerTurn - 卡牌定义基础每回合上限（0 表示不限次）。
	 * 返回值：BaseLimitPerTurn <= 0 时返回 0（不限次）；否则叠加 StrikeLimitDelta 并下限截断至 1。
	 */
	static int32 ResolveEffectiveStrikeLimit(const FHeroKillBattle& Battle, int32 Seat, int32 BaseLimitPerTurn);

	/**
	 * 按模拟支付后的剩余装备与光环计算出杀上限，不再读回已排除的虎符。
	 */
	static int32 ResolveEffectiveStrikeLimitIgnoring(
		const FHeroKillBattle& Battle,
		int32 Seat,
		int32 BaseLimitPerTurn,
		const TArray<int32>& IgnoredEquipmentIds);
};
