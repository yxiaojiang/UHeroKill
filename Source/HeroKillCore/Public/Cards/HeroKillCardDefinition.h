// 版权与工程归属：HeroKill
// 职责：定义纯 C++ 卡牌静态定义结构体（含效果引用与参数键值容器）及其基础结构校验。
// 依赖：仅依赖 UE Core（CoreMinimal.h），不引入 JSON/UObject/引擎世界依赖。
// 生命周期边界：只读配置快照数据结构，由 HeroKillData 或测试夹具构建后供规则核心只读访问。

#pragma once

#include "CoreMinimal.h"

/**
 * 卡牌主类型枚举。
 * 职责：对应冻结 Schema 中的 Basic / Trick / Equipment 三大主类别。
 */
enum class EHeroKillCardCategory : uint8
{
	/** 基础牌（如杀、闪、桃）。 */
	Basic = 0,

	/** 锦囊牌（含普通锦囊、普通判定与延时判定）。 */
	Trick,

	/** 装备牌（含纯属性装备与触发型装备）。 */
	Equipment
};

/**
 * 效果参数值类型标签。
 * 职责：在纯 C++ 核心层承载整数、字符串、布尔三类配置参数，避免直接耦合 JSON DOM。
 */
enum class EHeroKillEffectParamType : uint8
{
	/** 未初始化空值。 */
	None = 0,

	/** 整数参数（如 Damage、DrawCount、DistanceDelta）。 */
	Int,

	/** 字符串参数（如 SafeSuit、MatchColor、VirtualCardId）。 */
	String,

	/** 布尔参数。 */
	Bool
};

/**
 * 效果参数强类型值结构体。
 * 职责：保存单条效果参数的值与类型标签，提供类型安全的构造与读取方法。
 */
struct HEROKILLCORE_API FHeroKillEffectParamValue
{
public:
	/** 默认构造为空参数。 */
	FHeroKillEffectParamValue() = default;

	/** 构造整数类型参数值。 */
	static FHeroKillEffectParamValue MakeInt(int32 InValue);

	/** 构造字符串类型参数值。 */
	static FHeroKillEffectParamValue MakeString(FString InValue);

	/** 构造布尔类型参数值。 */
	static FHeroKillEffectParamValue MakeBool(bool bInValue);

	/** 返回当前存储的参数类型标签。 */
	EHeroKillEffectParamType GetType() const { return Type; }

	/** 当类型为 Int 时读取整数值并返回 true，否则返回 false。 */
	bool TryGetInt(int32& OutValue) const;

	/** 当类型为 String 时读取字符串值并返回 true，否则返回 false。 */
	bool TryGetString(FString& OutValue) const;

	/** 当类型为 Bool 时读取布尔值并返回 true，否则返回 false。 */
	bool TryGetBool(bool& OutValue) const;

private:
	/** 当前参数值的类型标签。 */
	EHeroKillEffectParamType Type = EHeroKillEffectParamType::None;

	/** 整数槽位（Type == Int 时有效）。 */
	int32 IntValue = 0;

	/** 布尔槽位（Type == Bool 时有效）。 */
	bool bBoolValue = false;

	/** 字符串槽位（Type == String 时有效）。 */
	FString StringValue;
};

/**
 * 单条效果处理器引用与参数定义。
 * 职责：表达卡牌（或后续技能）触发时引用的效果处理器稳定 ID 及其参数表。
 */
struct HEROKILLCORE_API FHeroKillEffectSpec
{
	/** 已注册的效果处理器稳定 ID（如 EFF_DEAL_DAMAGE）。 */
	FString HandlerId;

	/** 效果参数键值对（键为参数名，值为强类型参数值）。 */
	TMap<FString, FHeroKillEffectParamValue> Params;

	/**
	 * 校验单条效果定义自身结构合法性（HandlerId 不得为空且参数表不含 None 类型）。
	 * 参数：OutError - 校验失败时写入中文诊断原因。
	 * 返回值：结构合法返回 true，否则返回 false。
	 */
	bool Validate(FString& OutError) const;
};

/**
 * 卡牌静态定义结构体（纯 C++ 模型）。
 * 职责：承载单张牌种的全部静态规则元数据，供数据加载层校验后进入只读快照。
 * 依赖：仅依赖 FHeroKillEffectSpec 与 UE Core 容器。
 * 生命周期边界：值类型快照，进入对局后只读，不随局内状态改变。
 */
struct HEROKILLCORE_API FHeroKillCardDefinition
{
	/** 全局唯一稳定 ID（如 CARD_DEMO_STRIKE）。 */
	FString CardId;

	/** 面向玩家与日志显示的牌名。 */
	FString Name;

	/** 卡牌主类型（基础/锦囊/装备）。 */
	EHeroKillCardCategory Category = EHeroKillCardCategory::Basic;

	/** 卡牌子类型标识（如 Attack、DelayedJudgment、Weapon）。 */
	FString SubCategory;

	/** 允许使用时机标识（如 PlayPhase、ResponseToAttack）。 */
	FString Timing;

	/** 目标数量下限（>= 0）。 */
	int32 MinTargets = 0;

	/** 目标数量上限（>= MinTargets）。 */
	int32 MaxTargets = 0;

	/** 基础距离限制（>= 0；0 表示无额外距离限制或由处理器定义）。 */
	int32 BaseDistance = 0;

	/** 每回合使用次数限制（>= 0；0 表示不限次）。 */
	int32 LimitPerTurn = 0;

	/** 可用于响应该牌的卡牌稳定 ID 列表（如演武杀对应演武闪）。 */
	TArray<FString> ResponseCardIds;

	/** 按序执行的效果处理器与参数序列。 */
	TArray<FHeroKillEffectSpec> Effects;

	/** 触发型装备授予的技能稳定 ID（非触发型卡牌为空字符串）。 */
	FString GrantedSkillId;

	/** 是否启用该牌种。 */
	bool bEnabled = true;

	/**
	 * 校验单张卡牌静态定义自身的字段边界与结构完整性。
	 * 参数：OutError - 校验失败时写入中文诊断信息（含 CardId 与具体字段）。
	 * 返回值：结构合法返回 true，否则返回 false。
	 */
	bool Validate(FString& OutError) const;

	/**
	 * 将配置字符串（Basic/Trick/Equipment）解析为卡牌主类型枚举。
	 * 参数：
	 *   CategoryText - 主类型文本；
	 *   OutCategory - 解析成功时输出对应枚举。
	 * 返回值：合法主类型返回 true，否则返回 false。
	 */
	static bool TryParseCategory(const FString& CategoryText, EHeroKillCardCategory& OutCategory);
};
