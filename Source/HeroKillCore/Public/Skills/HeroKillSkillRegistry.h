// 版权与工程归属：HeroKill
// 职责：声明四类来源的技能注册表，以及同一时点的排序和出队前重验。
// 依赖：技能定义。不读取 JSON，不抽随机数。
// 生命周期边界：注册表持有运行时实例。跳过不会扣费、计次或抽数。

#pragma once

#include "CoreMinimal.h"
#include "Skills/HeroKillSkillDefinition.h"

/**
 * 运行时来源。
 * 职责：把英雄自带、主印、装备和临时状态分成四类。与槽位遍历顺序无关。
 */
enum class EHeroKillSkillInstanceSource : uint8
{
	Innate,
	MainSeal,
	Equipment,
	Temporary
};

/**
 * 已注册的一份技能实例。
 * 职责：记住稳定实例号和当前是否还能出队。
 * 依赖：无。
 * 生命周期边界：只存在于注册表里。
 */
struct HEROKILLCORE_API FHeroKillSkillInstance
{
	/** 单调分配的实例号。不按槽位重排。 */
	uint64 StableInstanceId = 0;

	/** 持有者座位。 */
	int32 OwnerSeat = -1;

	/** 四类来源之一。 */
	EHeroKillSkillInstanceSource Source = EHeroKillSkillInstanceSource::Innate;

	/** 技能定义 ID。 */
	FString DefId;

	/** 来源类别名，用于稳定键比较。 */
	FString SourceCategoryName;

	/** 持有者是否仍存活。 */
	bool bOwnerAlive = true;

	/** 来源是否还在。装备被拆后为 false。 */
	bool bPresent = true;

	/** 技能是否被禁用。 */
	bool bDisabled = false;

	/** 条件是否仍满足。 */
	bool bConditionMet = true;

	/** 目标是否仍合法。 */
	bool bTargetLegal = true;

	/** 费用是否仍够。 */
	bool bCostOk = true;

	/** 限次是否仍够。 */
	bool bLimitOk = true;
};

/**
 * 等待出队的触发器。
 * 职责：携带排序所需的阶段、优先级、座位和效果序号。
 * 依赖：无。
 * 生命周期边界：队列里的值。
 */
struct HEROKILLCORE_API FHeroKillSkillTrigger
{
	/** 对应的实例号。 */
	uint64 StableInstanceId = 0;

	/** 持有者座位。 */
	int32 OwnerSeat = -1;

	/** 阶段顺序。小的先出队。 */
	int32 PhaseOrder = 0;

	/** 显式优先级。大的先出队。 */
	int32 Priority = 0;

	/** 来源类别名。 */
	FString SourceCategoryName;

	/** 技能定义 ID。 */
	FString DefId;

	/** 效果序号。小的先出队。 */
	int32 EffectIndex = 0;
};

/**
 * 出队重验失败的记录。
 * 职责：说明为什么跳过，并证明没有扣费、计次或抽数。
 * 依赖：无。
 * 生命周期边界：返回值。
 */
struct HEROKILLCORE_API FHeroKillSkillSkip
{
	/** 为 true 时这次不出队执行。 */
	bool bSkipped = false;

	/** 跳过原因。 */
	FString Reason;

	/** 跳过时恒为 false。 */
	bool bCharged = false;

	/** 跳过时恒为 false。 */
	bool bCounted = false;

	/** 跳过时恒为 false。本接口不接收随机流。 */
	bool bRolled = false;
};

/**
 * 技能注册表。
 * 职责：每个来源只登记一次，并回答实例现在还能不能出队。
 * 依赖：无。
 * 生命周期边界：值对象。调用方持有。
 */
class HEROKILLCORE_API FHeroKillSkillRegistry
{
public:
	/**
	 * 登记一份来源。
	 * 参数：OwnerSeat、Source、DefId 组成唯一来源；OutInstance - 新实例；OutError - 重复登记的原因。
	 * 返回值：第一次登记返回 true。同一来源再登记返回 false，且不分配新实例号。
	 */
	bool TryRegister(int32 OwnerSeat, EHeroKillSkillInstanceSource Source, const FString& DefId, FHeroKillSkillInstance& OutInstance, FString& OutError);

	/** 已登记的实例数。 */
	int32 Num() const { return Instances.Num(); }

	/** 按实例号查找。没有时返回空。 */
	const FHeroKillSkillInstance* Find(uint64 StableInstanceId) const;

	/** 禁用技能。出队重验会因此跳过。 */
	bool TryDisable(uint64 StableInstanceId, FString& OutError);

	/** 标记装备来源已被拆掉。 */
	bool TryDetach(uint64 StableInstanceId, FString& OutError);

	/** 标记持有者阵亡。该座位上的实例出队时都会跳过。 */
	void KillOwner(int32 OwnerSeat);

	/**
	 * 出队前或确认前重验。
	 * 参数：InstanceId - 要检查的实例；OutSkip - 失败时的跳过记录。
	 * 返回值：仍可执行返回 true。失败时 OutSkip 的三项消耗都是 false。
	 */
	bool TryRecheck(uint64 StableInstanceId, FHeroKillSkillSkip& OutSkip) const;

private:
	/** 下一个实例号。从 1 起，不按来源类别跳号。 */
	uint64 NextInstanceId = 1;

	/** 已登记实例。 */
	TArray<FHeroKillSkillInstance> Instances;

	/**
	 * 同一持有者、来源类别和定义只允许一份。
	 * 参数：三个来源字段。
	 * 返回值：已存在返回 true。
	 */
	bool ContainsSource(int32 OwnerSeat, EHeroKillSkillInstanceSource Source, const FString& DefId) const;
};

/**
 * 同一时点的触发队列。
 * 职责：按固定顺序排序，并在出队执行前和确认提交前各做一次重验。
 * 依赖：注册表的当前状态。
 * 生命周期边界：值对象。排序不修改注册表。
 */
class HEROKILLCORE_API FHeroKillSkillQueue
{
public:
	/** 放入候选。排序前的放入顺序不影响最终顺序。 */
	void Add(const FHeroKillSkillTrigger& Trigger);

	/**
	 * 按阶段、优先级、座次和稳定键排序。
	 * 参数：ActiveSeat - 当前行动者。座次从他起算。
	 * 返回值：无。
	 */
	void Sort(int32 ActiveSeat);

	/** 排序后的只读序列。 */
	const TArray<FHeroKillSkillTrigger>& GetOrdered() const { return Ordered; }

	/**
	 * 出队即将执行前重验。
	 * 参数：Index - 排序后的下标；Registry - 当前实例状态；OutSkip - 失败记录。
	 * 返回值：可以执行返回 true。
	 */
	bool TryPrepareExecute(int32 Index, const FHeroKillSkillRegistry& Registry, FHeroKillSkillSkip& OutSkip) const;

	/**
	 * 等待玩家确认返回提交前再重验一次。规则与出队前相同。
	 * 参数同上。
	 * 返回值：仍可提交返回 true。
	 */
	bool TryPrepareConfirm(int32 Index, const FHeroKillSkillRegistry& Registry, FHeroKillSkillSkip& OutSkip) const;

private:
	/** 排序后的候选。 */
	TArray<FHeroKillSkillTrigger> Ordered;

	/**
	 * 两个检查点共用的重验。
	 * 参数：Trigger - 候选；Registry - 实例状态；OutSkip - 失败记录。
	 * 返回值：通过返回 true。
	 */
	bool Recheck(const FHeroKillSkillTrigger& Trigger, const FHeroKillSkillRegistry& Registry, FHeroKillSkillSkip& OutSkip) const;
};
