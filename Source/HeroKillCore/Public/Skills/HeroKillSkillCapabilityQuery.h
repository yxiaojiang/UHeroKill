// 版权与工程归属：HeroKill
// 职责：提供中立只读技能能力查询（数值参数消费真值、测试保留命名拒绝门禁、EFF_TRIGGER_TIMING 末项校验），供旧执行器（隔离期）、单将配装校验与新内核三方共用。
// 依赖：仅依赖 UE Core、HeroKillCardDefinition.h 与 HeroKillSkillDefinition.h，零战斗状态与旧调度器耦合。
// 生命周期边界：纯无状态只读工具类，不修改输入、不产生副作用、热路径零 UObject 分配。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillCardDefinition.h"
#include "Skills/HeroKillSkillDefinition.h"

/**
 * 技能能力与安全命名中立只读查询模块。
 * 职责：
 * 1. 维护 DoesSkillConsumeNumericParamForCards 唯一真值（完整保留 TargetCount / DrawCount / Heal / DamageDelta / Distance / AttackRange 四类上下文判定）。
 * 2. 维护 006-05.26 测试保留处理号与测试保留时机命名拒绝门禁，供 Data 层 JSON 校验与 Core 运行时共用。
 * 3. 维护 S21 契约的 EFF_TRIGGER_TIMING 末项与禁重校验，防止任意入口放宽既有约束。
 */
class HEROKILLCORE_API FHeroKillSkillCapabilityQuery
{
public:
	/**
	 * 判断单条效果在给定卡牌查找回调上下文中是否真实消费指定数值参数（N1 唯一底层真值）。
	 */
	static bool DoesEffectConsumeNumericParam(
		TFunctionRef<const FHeroKillCardDefinition*(const FString&)> FindCardById,
		const FHeroKillEffectSpec& Effect,
		const FString& ParamName);

	/**
	 * 判断单条效果在给定卡牌定义表上下文中是否真实消费指定数值参数。
	 */
	static bool DoesEffectConsumeNumericParamForCards(
		const TMap<FString, FHeroKillCardDefinition>* CardsById,
		const FHeroKillEffectSpec& Effect,
		const FString& ParamName);

	/**
	 * 判断指定技能在给定卡牌定义表上下文中是否真实消费指定数值参数。
	 * 参数：
	 * - CardsById：卡牌定义表指针（用于解析 EFF_VIRTUAL_CARD_CONVERT 的 VirtualCardId 首效果是否为 EFF_DEAL_DAMAGE，可为空）。
	 * - Def：待查询的技能静态定义。
	 * - ParamName：辅印数值修正参数名（如 TargetCount、DrawCount、Heal、DamageDelta、Distance、AttackRange）。
	 * 返回值：真实消费返回 true，否则返回 false。
	 */
	static bool DoesSkillConsumeNumericParamForCards(
		const TMap<FString, FHeroKillCardDefinition>* CardsById,
		const FHeroKillSkillDefinition& Def,
		const FString& ParamName);

	/**
	 * 判断效果处理器 ID 是否属于测试保留命名空间（如 EFF_TEST_、TEST_、PILOT_TEST_）。
	 * 参数：HandlerId - 待检处理器标识。
	 * 返回值：属于测试保留命名空间返回 true（正式/演示 JSON 与普通开局必须拒绝）。
	 */
	static bool IsReservedTestHandlerId(const FString& HandlerId);

	/**
	 * 判断订阅时机或触发时机字符串是否属于测试保留命名空间（如 TEST_、TIMING_TEST_、ON_TEST_）。
	 * 参数：Timing - 待检时机字符串。
	 * 返回值：属于测试保留命名空间返回 true（正式/演示 JSON 与普通开局必须拒绝）。
	 */
	static bool IsReservedTestTiming(const FString& Timing);

	/**
	 * 校验技能效果链中 EFF_TRIGGER_TIMING 的位置与数量约束（保留 S21 末项限制不放宽）。
	 * 参数：
	 * - Def：待检技能静态定义。
	 * - OutError：校验失败时写入中文诊断原因。
	 * 返回值：符合契约返回 true；若 EFF_TRIGGER_TIMING 出现在非末项或重复出现则返回 false。
	 */
	static bool ValidateTriggerTimingTerminalConstraint(
		const FHeroKillSkillDefinition& Def,
		FString& OutError);
};
