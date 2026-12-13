// 版权与工程归属：HeroKill
// 职责：定义技能静态模型。不读取 JSON，也不持有运行时实例。
// 依赖：仅 UE Core。概率范围由加载侧用万分比规则再校验。
// 生命周期边界：值类型。加载成功后放进只读快照。

#pragma once

#include "CoreMinimal.h"

/**
 * JSON 里的技能来源类别。
 * 职责：区分英雄自带、主印和装备技能。临时状态只在运行时注册。
 */
enum class EHeroKillSkillDefSource : uint8
{
	Innate,
	MainSeal,
	Equipment
};

/**
 * 发动方式。
 * 职责：区分主动、可选触发、强制触发和被动。
 */
enum class EHeroKillSkillTriggerMode : uint8
{
	Active,
	OptionalTrigger,
	MandatoryTrigger,
	Passive
};

/**
 * 判定单位。
 * 职责：说明一次概率判定按什么计数。
 */
enum class EHeroKillSkillJudgmentUnit : uint8
{
	PerCard,
	PerTarget,
	PerDamageEvent,
	PerDamagePoint
};

/**
 * 计次策略。
 * 职责：标明次数记在发动时还是成功时。本步只保存，不执行扣次。
 */
enum class EHeroKillSkillCountPolicy : uint8
{
	OnActivate,
	OnSuccess
};

/**
 * 限次重置时点。
 */
enum class EHeroKillSkillResetTiming : uint8
{
	Turn,
	Match
};

/**
 * 重入策略。
 */
enum class EHeroKillSkillReentryPolicy : uint8
{
	Allow,
	Deny
};

/**
 * 一条技能定义。
 * 职责：保存加载后的静态字段。缺省字段使用构造值。
 * 依赖：上面的枚举。
 * 生命周期边界：快照内只读。
 */
struct HEROKILLCORE_API FHeroKillSkillDefinition
{
	/** 技能稳定 ID。 */
	FString SkillId;

	/** 显示名。 */
	FString Name;

	/** 定义来源类别。 */
	EHeroKillSkillDefSource SourceCategory = EHeroKillSkillDefSource::Innate;

	/** 发动方式。 */
	EHeroKillSkillTriggerMode TriggerMode = EHeroKillSkillTriggerMode::Active;

	/** 监听时点。空表示文件没写。 */
	FString ListenTiming;

	/** 条件谓词 ID。空表示没有额外条件。 */
	TArray<FString> ConditionIds;

	/** 目标规则。缺省为 Any。 */
	FString TargetRule = TEXT("Any");

	/** 费用里要交出的牌张数。 */
	int32 CostCardCount = 0;

	/** 费用里要弃置的牌张数。 */
	int32 CostDiscardCount = 0;

	/** 基础万分比。必须已在 0..10000。 */
	int32 BaseProbBp = 10000;

	/** 每回合上限。0 表示不限。 */
	int32 LimitPerTurn = 0;

	/** 整局上限。0 表示不限。文件缺省时为 0。 */
	int32 LimitPerMatch = 0;

	/** 显式优先级。缺省 0。 */
	int32 Priority = 0;

	/** 判定单位。缺省按牌。 */
	EHeroKillSkillJudgmentUnit JudgmentUnit = EHeroKillSkillJudgmentUnit::PerCard;

	/** 计次策略。缺省按发动。 */
	EHeroKillSkillCountPolicy CountPolicy = EHeroKillSkillCountPolicy::OnActivate;

	/** 重置时点。缺省每回合。 */
	EHeroKillSkillResetTiming ResetTiming = EHeroKillSkillResetTiming::Turn;

	/** 重入策略。缺省允许。 */
	EHeroKillSkillReentryPolicy ReentryPolicy = EHeroKillSkillReentryPolicy::Allow;

	/** 判定前是否先询问。 */
	bool bAskBeforeRoll = false;

	/** 是否启用。 */
	bool bEnabled = true;

	/** 效果处理器 ID，按文件顺序。 */
	TArray<FString> EffectHandlerIds;
};
