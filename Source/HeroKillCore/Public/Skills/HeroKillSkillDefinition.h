// 版权与工程归属：HeroKill
// 职责：定义技能静态模型、强类型费用结构体（FHeroKillSkillCost）与效果列表引用。不读取 JSON，也不持有运行时实例。
// 依赖：UE Core、HeroKillCardAttributes.h（颜色枚举）与 HeroKillCardDefinition.h（FHeroKillEffectSpec）。
// 生命周期边界：值类型。加载成功后放进只读快照并深拷贝入局。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillCardAttributes.h"
#include "Cards/HeroKillCardDefinition.h"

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
 * 同名技能冲突策略（Step 21）。
 * 职责：决定同一持有者从多来源获得同定义 ID 技能时的装配与结算行为。
 */
enum class EHeroKillSameNameConflictPolicy : uint8
{
	/** 拒绝装配：已有有效同名实例时直接拒绝。 */
	Reject,

	/** 合并：维护贡献者集合，共享同一实例、一次判定与一份限次；移除单个贡献者后仅重算余项。 */
	Merge,

	/** 独立判定：各自拥有独立实例号、独立计数与独立触发判定。 */
	Independent
};

/**
 * 强类型技能费用定义。
 * 职责：约束技能发动前需要检查的用牌张数、弃牌张数与可选颜色门槛。
 * 依赖：EHeroKillCardColor。
 * 生命周期边界：值类型，隶属于 FHeroKillSkillDefinition。
 */
struct HEROKILLCORE_API FHeroKillSkillCost
{
	/** 费用里要交出/转化的牌张数（必须 >= 0）。 */
	int32 CardCount = 0;

	/** 费用里要弃置的牌张数（必须 >= 0）。 */
	int32 DiscardCount = 0;

	/** 是否要求所消耗的牌具备指定颜色。 */
	bool bHasRequiredColor = false;

	/** 可选颜色要求（仅允许 Red 或 Black；未指定时为 None）。 */
	EHeroKillCardColor RequiredColor = EHeroKillCardColor::None;
};

/** 辅印追加到生效技能定义上的运行时子效果条目（执行时单独分配父子事件并计入预算）。 */
struct HEROKILLCORE_API FHeroKillSealAppendedRuntimeEffect
{
	/** 稳定来源键（与辅槽装配顺序无关）。 */
	FString SourceKey;

	/** 辅印修正 ID。 */
	FString ModifierId;

	/** 已注册子效果处理器与参数。 */
	FHeroKillEffectSpec Effect;
};

/**
 * 一条技能定义。
 * 职责：保存加载后的静态字段、强类型费用与强类型效果参数。缺省字段使用构造值。
 * 依赖：上面的枚举、FHeroKillSkillCost、FHeroKillEffectSpec。
 * 生命周期边界：快照内只读，开局深拷贝入局。
 */
struct HEROKILLCORE_API FHeroKillSkillDefinition
{
	/** 技能稳定 ID。 */
	FString SkillId;

	/** 显示名。 */
	FString Name;

	/** 可供辅印选择的稳定技能标签。 */
	TArray<FString> Tags;

	/** 定义来源类别。 */
	EHeroKillSkillDefSource SourceCategory = EHeroKillSkillDefSource::Innate;

	/** 发动方式。 */
	EHeroKillSkillTriggerMode TriggerMode = EHeroKillSkillTriggerMode::Active;

	/** 监听时点。空表示文件没写。 */
	FString ListenTiming;

	/** 条件谓词 ID。空表示没有额外条件。 */
	TArray<FString> ConditionIds;

	/** 目标规则。缺省为 Any（允许 None / Self / Other / Any）。 */
	FString TargetRule = TEXT("Any");

	/** 强类型费用定义。 */
	FHeroKillSkillCost Cost;

	/** 费用里要交出的牌张数（与 Cost.CardCount 保持同步，兼容既有访问）。 */
	int32 CostCardCount = 0;

	/** 费用里要弃置的牌张数（与 Cost.DiscardCount 保持同步，兼容既有访问）。 */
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

	/** 同名冲突策略（Step 21）。缺省拒绝装配，保持向后兼容。 */
	EHeroKillSameNameConflictPolicy SameNamePolicy = EHeroKillSameNameConflictPolicy::Reject;

	/** 判定前是否先询问。 */
	bool bAskBeforeRoll = false;

	/** 是否启用。 */
	bool bEnabled = true;

	/** 强类型效果列表（按文件顺序保留 HandlerId 与带类型校验的参数）。 */
	TArray<FHeroKillEffectSpec> Effects;

	/** 辅印按确定性顺序追加的子效果（运行时随父事件单独压栈计预算，不污染基础 Effects）。 */
	TArray<FHeroKillSealAppendedRuntimeEffect> AppendedSealEffects;

	/** 辅印 NumericParam 对攻击/转化距离的整数增量合计。 */
	int32 SealAttackRangeDelta = 0;

	/** 辅印 NumericParam 对有效目标数的整数增量合计。 */
	int32 SealTargetCountDelta = 0;

	/** 效果处理器 ID，按文件顺序（与 Effects 同步，兼容既有访问）。 */
	TArray<FString> EffectHandlerIds;
};
