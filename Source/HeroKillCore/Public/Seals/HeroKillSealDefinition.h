// 版权与工程归属：HeroKill
// 职责：定义主印、辅印、品质等级表、绑定作用域与四类修正的纯 C++ 值模型。
// 依赖：UE Core、技能定义与效果参数模型；不依赖 JSON、UObject 或对局运行时。
// 生命周期边界：由 HeroKillData 构建后放入不可变静态数据快照，进入对局前只读复制。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillCardDefinition.h"
#include "Skills/HeroKillSkillDefinition.h"

/** 主印或辅印类别。 */
enum class EHeroKillSealCategory : uint8
{
	Main = 0,
	Support
};

/** 印的品质等级，等级范围由 FHeroKillSealQualityTable 固定提供。 */
enum class EHeroKillSealQuality : uint8
{
	Common = 0,
	Rare,
	Epic,
	Legendary
};

/** 修正绑定范围。Step 24 再将范围解析为具体槽位实例。 */
enum class EHeroKillSealBindingScope : uint8
{
	Owner = 0,
	OwnerMainSeal,
	Target,
	Global
};

/** 辅印修正四类。 */
enum class EHeroKillSealModifierKind : uint8
{
	Probability = 0,
	NumericParam,
	QuotaCostCondition,
	AppendedSubEffect
};

/** 修正运算符，按 kind 校验允许的子集。 */
enum class EHeroKillSealModifierOp : uint8
{
	AddBp = 0,
	AddRelativeBp,
	ClampMin,
	ClampMax,
	Override,
	Add,
	AppendEffect,
	AppendCondition,
	ReplaceCondition
};

/** 固定品质等级范围表，拒绝越过产品冻结范围的等级。 */
struct HEROKILLCORE_API FHeroKillSealQualityTable
{
	/** 解析品质文本。 */
	static bool TryParse(const FString& Text, EHeroKillSealQuality& OutQuality);

	/** 返回品质的最小/最大合法等级。 */
	static bool TryGetRange(EHeroKillSealQuality Quality, int32& OutMinLevel, int32& OutMaxLevel);

	/** 返回稳定的品质文本，用于日志与诊断。 */
	static FString ToString(EHeroKillSealQuality Quality);
};

/** 主印或辅印的单级参数表项。 */
struct HEROKILLCORE_API FHeroKillSealLevelDefinition
{
	/** 级别，必须在所属品质范围与印自身 maxLevel 内。 */
	int32 Level = 0;

	/** 该级别的通用整数/字符串/布尔参数。 */
	TMap<FString, FHeroKillEffectParamValue> Parameters;

	/** 该级别对授予技能的等级覆写。 */
	TMap<FString, int32> SkillLevels;
};

/** 追加子效果修正的结构化值。 */
struct HEROKILLCORE_API FHeroKillSealAppendedSubEffect
{
	/** 子效果触发时点。 */
	FString TriggerTiming;

	/** 追加效果必须同时满足的已注册条件谓词。 */
	TArray<FString> ConditionIds;

	/** 已注册效果处理器与强类型参数。 */
	FHeroKillEffectSpec Effect;
};

/** 修正值的强类型联合体，避免把 JSON DOM 泄露进核心。 */
struct HEROKILLCORE_API FHeroKillSealModifierValue
{
	enum class EType : uint8
	{
	None = 0,
	Int,
	String,
	SubEffect
	};

	EType Type = EType::None;
	int32 IntValue = 0;
	FString StringValue;
	FHeroKillSealAppendedSubEffect SubEffect;

	static FHeroKillSealModifierValue MakeInt(int32 Value)
	{
		FHeroKillSealModifierValue Result;
		Result.Type = EType::Int;
		Result.IntValue = Value;
		return Result;
	}
};

/** 辅印统一八元组修正模型。 */
struct HEROKILLCORE_API FHeroKillSealModifierDefinition
{
	/** 修正稳定 ID。 */
	FString ModifierId;
	/** 绑定范围。 */
	EHeroKillSealBindingScope Scope = EHeroKillSealBindingScope::Owner;
	/** 目标技能稳定 ID。 */
	FString TargetSkillId;
	/** 使用标签时 TargetSkillId 为空；主槽作用域可选指定零基主槽编号。 */
	FString TargetSkillTag;
	int32 TargetMainSlotIndex = INDEX_NONE;
	/** 四类修正之一。 */
	EHeroKillSealModifierKind Kind = EHeroKillSealModifierKind::Probability;
	/** 目标参数名。 */
	FString Parameter;
	/** 修正运算符。 */
	EHeroKillSealModifierOp Op = EHeroKillSealModifierOp::Add;
	/** 强类型修正值。 */
	FHeroKillSealModifierValue Value;
	/** 同一目标下的确定性优先级。 */
	int32 Priority = 0;
};

/** 主印静态定义。 */
struct HEROKILLCORE_API FHeroKillMainSealDefinition
{
	FString SealId;
	FString Name;
	EHeroKillSealCategory Category = EHeroKillSealCategory::Main;
	EHeroKillSealQuality Quality = EHeroKillSealQuality::Common;
	int32 Level = 1;
	int32 MaxLevel = 1;
	/** 正式星级（1..5）；0 表示沿用旧品质演示兼容模式。 */
	int32 Star = 0;
	/** 是否为英雄原生专属技能主印（为 true 时正式模式禁止作为主印装备）。 */
	bool bInnateExclusive = false;
	EHeroKillSealBindingScope BindingScope = EHeroKillSealBindingScope::Owner;
	TArray<FString> ApplicableHeroIds;
	TArray<FString> ExcludedHeroIds;
	TArray<FString> GrantedSkillIds;
	EHeroKillSameNameConflictPolicy DuplicatePolicy = EHeroKillSameNameConflictPolicy::Reject;
	FString ExclusiveGroup;
	TArray<FHeroKillSealLevelDefinition> Levels;
	bool bEnabled = true;

	/** 按 RequestedLevel 查询等级参数。成功时返回 true，OutDefinition 指向本定义内的表项，OutReason 清空；失败时返回 false，指针清空并写入越界或缺项原因。指针在等级表修改或销毁后失效。 */
	bool TryGetLevelDefinition(int32 RequestedLevel, const FHeroKillSealLevelDefinition*& OutDefinition, FString& OutReason) const;

	/**
	 * 计算正式模式辅印万分比阈值：BaseBp(500/1000/1500/2000/3000) + (Level - 1) * 100。
	 * 参数：Star - 1..5 星级；Level - 1..50 等级；OutBp - 输出万分比；OutReason - 越界原因。
	 * 返回值：星级与等级均合法返回 true。
	 */
	static bool ComputeOfficialProbabilityBp(int32 Star, int32 Level, int32& OutBp, FString& OutReason);
};

/** 辅印静态定义。 */
struct HEROKILLCORE_API FHeroKillSupportSealDefinition
{
	FString SealId;
	FString Name;
	EHeroKillSealCategory Category = EHeroKillSealCategory::Support;
	EHeroKillSealQuality Quality = EHeroKillSealQuality::Common;
	int32 Level = 1;
	int32 MaxLevel = 1;
	/** 正式星级（1..5）；0 表示沿用旧品质演示兼容模式。 */
	int32 Star = 0;
	/** 辅印种属分组 ID（用于正式模式跨星级禁同种叠装）；为空时按 SealId 视为同种。 */
	FString SupportGroupId;
	EHeroKillSealBindingScope BindingScope = EHeroKillSealBindingScope::Owner;
	TArray<FString> ApplicableHeroIds;
	TArray<FString> ExcludedHeroIds;
	EHeroKillSameNameConflictPolicy DuplicatePolicy = EHeroKillSameNameConflictPolicy::Reject;
	FString ExclusiveGroup;
	TArray<FHeroKillSealLevelDefinition> Levels;
	TArray<FHeroKillSealModifierDefinition> Modifiers;
	bool bEnabled = true;

	/** 按 RequestedLevel 查询等级参数。成功时返回 true，OutDefinition 指向本定义内的表项，OutReason 清空；失败时返回 false，指针清空并写入越界或缺项原因。指针在等级表修改或销毁后失效。 */
	bool TryGetLevelDefinition(int32 RequestedLevel, const FHeroKillSealLevelDefinition*& OutDefinition, FString& OutReason) const;

	/**
	 * 计算正式模式辅印万分比阈值：BaseBp(500/1000/1500/2000/3000) + (Level - 1) * 100。
	 * 参数：Star - 1..5 星级；Level - 1..50 等级；OutBp - 输出万分比；OutReason - 越界原因。
	 * 返回值：星级与等级均合法返回 true。
	 */
	static bool ComputeOfficialProbabilityBp(int32 Star, int32 Level, int32& OutBp, FString& OutReason);
};
