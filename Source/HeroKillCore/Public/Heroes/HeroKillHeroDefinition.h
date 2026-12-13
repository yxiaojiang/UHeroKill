// 版权与工程归属：HeroKill
// 职责：定义英雄静态配置的纯 C++ 模型，供对局开始时深拷贝成玩家快照。
// 依赖：仅 UE Core。不读取 JSON，也不依赖 HeroKillData。
// 生命周期边界：值类型只读配置。对局持有自己的副本，局外再改来源对象不影响进行中的对局。

#pragma once

#include "CoreMinimal.h"

/**
 * 英雄静态定义。
 * 职责：记录英雄 ID、名称、阵营、体力、自带技能、印槽数量与资源路径。
 * 依赖：UE Core 字符串与数组。
 * 生命周期边界：值类型。冻结 Schema 未写的阵营、印槽和资源路径使用缺省值，旧演示文件仍可加载。
 */
struct HEROKILLCORE_API FHeroKillHeroDefinition
{
	/** 英雄稳定 ID，例如 HERO_DEMO_VANGUARD。 */
	FString HeroId;

	/** 显示名称。 */
	FString Name;

	/**
	 * 阵营标识。冻结 Schema 没有该字段。
	 * 缺省为空字符串，表示未指定阵营，不把旧文件判为失败。
	 */
	FString Faction;

	/** 初始体力。合法范围为 1..MaxHp。 */
	int32 InitialHp = 0;

	/** 体力上限。必须大于 0。 */
	int32 MaxHp = 0;

	/** 自带技能稳定 ID 列表。元素必须是不含空白的标识符，且同一英雄内不重复。 */
	TArray<FString> InnateSkillIds;

	/** 主印槽数量。缺省 0。负数非法。 */
	int32 MainSealSlotCount = 0;

	/** 辅印槽数量。缺省 0。负数非法。 */
	int32 SupportSealSlotCount = 0;

	/** 资源路径引用。缺省为空，表示未指定资源。 */
	FString ResourcePath;

	/** 是否启用。禁用英雄仍可被数据层保存，绑定前由调用方决定是否使用。 */
	bool bEnabled = true;

	/**
	 * 校验英雄定义的数值与技能 ID 格式。
	 * 参数：OutError - 失败时的中文原因。
	 * 返回值：合法返回 true。体力上限小于等于 0、初始体力越界、负数印槽或非法技能格式时返回 false。
	 */
	bool Validate(FString& OutError) const;
};
