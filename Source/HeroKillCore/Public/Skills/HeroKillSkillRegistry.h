// 版权与工程归属：HeroKill
// 职责：声明四类来源的技能注册表、实时对局双点重验上下文，以及同一时点的稳定排序与出队/确认前重验。
// 依赖：技能定义。不读取 JSON，不抽随机数。
// 生命周期边界：注册表持有运行时实例与真实锚点/已用次数。跳过不扣费、不计次、不抽数。

#pragma once

#include "CoreMinimal.h"
#include "Skills/HeroKillSkillDefinition.h"

class FHeroKillBattle;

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
 * 合并同名技能时的单条来源贡献者记录（Step 21）。
 * 职责：追踪合并实例下的单个来源锚点与可选万分比加成，支持卸除单个贡献者后按余项重算而不影响其他贡献者。
 * 依赖：EHeroKillSkillInstanceSource。
 * 生命周期边界：隶属于 FHeroKillSkillInstance::Contributors。
 */
struct HEROKILLCORE_API FHeroKillSkillContributor
{
	/** 贡献者单调唯一号。 */
	uint64 ContributorId = 0ULL;

	/** 该贡献者的来源类别。 */
	EHeroKillSkillInstanceSource Source = EHeroKillSkillInstanceSource::Innate;

	/** 来源类别名。 */
	FString SourceCategoryName;

	/** 装备来源绑定的局内实体牌 ID（非装备来源为 0）。 */
	int32 BoundEntityCardId = 0;

	/** 临时状态来源绑定的持续状态 ID（非临时状态来源为空）。 */
	FString BoundStatusId;

	/** 主印装配身份，随对应槽位卸下或替换失效。 */
	uint64 BoundMainSealId = 0;

	/** 该贡献者额外提供的万分比概率修正（合并时按仍在位贡献者汇总，移除后立即重算）。 */
	int32 ProbBonusBp = 0;

	/** 该贡献者是否仍在位。 */
	bool bPresent = true;
};

/**
 * 已注册的一份技能实例。
 * 职责：记住稳定实例号、真实来源锚点（装备实体 ID / 临时状态 ID）与本回合/整局已用次数。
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

	/** 装备来源绑定的局内实体牌 ID（非装备来源为 0）。 */
	int32 BoundEntityCardId = 0;

	/** 临时状态来源绑定的持续状态 ID（非临时状态来源为空）。 */
	FString BoundStatusId;

	/** 主印装配身份，独立实例以此区分同名主印来源。 */
	uint64 BoundMainSealId = 0;

	/** 本回合已用次数（每回合重置型技能在回合末归零）。 */
	int32 UsedThisTurn = 0;

	/** 整局已用次数（整局不重置，仅在新局初始化时归零）。 */
	int32 UsedThisMatch = 0;

	/** 持有者是否仍存活（旧离线重验接口保留）。 */
	bool bOwnerAlive = true;

	/** 来源是否还在。装备被拆后为 false。 */
	bool bPresent = true;

	/** 技能是否被禁用。 */
	bool bDisabled = false;

	/** 条件是否仍满足（旧离线重验接口保留）。 */
	bool bConditionMet = true;

	/** 目标是否仍合法（旧离线重验接口保留）。 */
	bool bTargetLegal = true;

	/** 费用是否仍够（旧离线重验接口保留）。 */
	bool bCostOk = true;

	/** 限次是否仍够（旧离线重验接口保留）。 */
	bool bLimitOk = true;

	/** 合并同名技能策略下维护的来源贡献者集合（Step 21；为空时回退至实例自身单一来源字段）。 */
	TArray<FHeroKillSkillContributor> Contributors;
};

/**
 * 实时对局技能重验上下文（19B）。
 * 职责：把当前对局只读引用与事件目标上下文传入出队前与确认前两个检查点。
 * 依赖：FHeroKillBattle（前向声明）。
 * 生命周期边界：单次重验调用期间的临时值，不持有对局所有权。
 */
struct HEROKILLCORE_API FHeroKillSkillRecheckContext
{
	/** 当前对局只读指针。 */
	const FHeroKillBattle* Battle = nullptr;

	/** 当前触发上下文是否携带明确目标座位。 */
	bool bHasTargetSeat = false;

	/** 当前触发上下文的目标座位（bHasTargetSeat 为 false 时忽略）。 */
	int32 TargetSeat = -1;

	/** 关联的事件号。 */
	uint64 EventId = 0ULL;

	/** 当前实际触发时点（主动技统一填 ActivePlayPhase，被动填监听时点）。 */
	FString TriggerTiming;

	/** 是否在重验内部直接校验生效效果可执行性与强制技选牌费用（初筛阶段若由调用方记录跳过则传 false）。 */
	bool bEnforceExecutableAndMandatoryCost = true;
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

	/** 该触发器实际命中的监听时点名称（同一派发周期可按 PhaseOrder 承载 AfterDealDamage / AfterTakeDamage）。 */
	FString ListenTiming;

	/** 该触发器是否已从事件上下文解析出独立的预绑技能效果目标座位。 */
	bool bHasEffectTargetSeat = false;

	/** 该触发器独立解析后的技能效果目标座位（bHasEffectTargetSeat 为 false 时忽略）。 */
	int32 EffectTargetSeat = -1;
};

/**
 * 出队或确认重验失败的记录。
 * 职责：说明为什么跳过。零消耗由调用方在每次重验前/后比对牌区、计次与随机流快照直接验证。
 * 依赖：无。
 * 生命周期边界：返回值。
 */
struct HEROKILLCORE_API FHeroKillSkillSkip
{
	/** 为 true 时这次不出队执行。 */
	bool bSkipped = false;

	/** 跳过原因。 */
	FString Reason;
};

/**
 * 技能注册表。
 * 职责：每个来源只登记一次，维护真实来源锚点与已用次数，并回答实例在实时对局中是否仍可执行。
 * 依赖：FHeroKillBattle（仅在实时重验时只读访问）。
 * 生命周期边界：值对象。调用方持有。
 */
class HEROKILLCORE_API FHeroKillSkillRegistry
{
public:
	/** 核心当前支持的最大座位数上限（2～7 人局座位号 0..6）。 */
	static constexpr int32 MaxSupportedSeats = 7;

	/**
	 * 登记一份来源。
	 * 参数：OwnerSeat、Source、DefId 组成唯一来源；OutInstance - 新实例；OutError - 重复登记的原因。
	 * 返回值：第一次登记返回 true。同一来源再登记返回 false，且不分配新实例号。
	 */
	bool TryRegister(int32 OwnerSeat, EHeroKillSkillInstanceSource Source, const FString& DefId, FHeroKillSkillInstance& OutInstance, FString& OutError);

	/**
	 * 带真实来源锚点登记一份技能实例（19B）。
	 * 参数：BoundEntityCardId - 装备来源实体 ID；BoundStatusId - 临时状态 ID。
	 * 返回值：登记成功返回 true；锚点缺失或重复登记返回 false。
	 */
	bool TryRegisterWithAnchor(
		int32 OwnerSeat,
		EHeroKillSkillInstanceSource Source,
		const FString& DefId,
		int32 BoundEntityCardId,
		const FString& BoundStatusId,
		FHeroKillSkillInstance& OutInstance,
		FString& OutError);

	/**
	 * 注销指定实体装备的所有来源贡献，移除已无贡献者的实例。
	 * 参数：OwnerSeat - 装备原持有者；EntityCardId - 离开装备区的实体牌。无匹配时无操作，无返回值。
	 */
	void UnregisterEquipment(int32 OwnerSeat, int32 EntityCardId);

	/** 已登记的实例数。 */
	int32 Num() const { return Instances.Num(); }

	/** 按实例号查找。没有时返回空。 */
	const FHeroKillSkillInstance* Find(uint64 StableInstanceId) const;

	/** 只读获取全部已登记的技能实例列表。 */
	const TArray<FHeroKillSkillInstance>& GetAllInstances() const { return Instances; }

	/**
	 * 真实计次累加（Step 20）：按稳定实例号同步累加本回合与整局已用次数。
	 * 参数：StableInstanceId - 目标技能实例号；OutError - 找不到实例时的中文原因。
	 * 返回值：累加成功返回 true。
	 */
	bool TryIncrementUsage(uint64 StableInstanceId, FString& OutError);

	/**
	 * 回合末限次重置（Step 20）：按技能定义 ResetTiming 执行每回合重置；
	 * 参数：SkillsById - 当前对局深拷贝的技能定义表，用于查询各实例的 ResetTiming；
	 * 行为与返回值：无返回值。ResetTiming 为 Turn（或定义缺省）时清零 UsedThisTurn；
	 * ResetTiming 为 Match 时不重置 UsedThisTurn；UsedThisMatch 整局永不在此处清零，仅在新局创建时重建归零。
	 */
	void ResetTurnUsage(const TMap<FString, FHeroKillSkillDefinition>& SkillsById);

	/** 禁用技能。出队与确认重验会因此跳过；被动光环立即撤销。 */
	bool TryDisable(uint64 StableInstanceId, FString& OutError);

	/**
	 * 恢复已禁用的技能（Step 21）：幂等清除禁用标记，被动光环实时恢复且绝不重复叠加。
	 * 参数：StableInstanceId - 目标技能实例号；OutError - 找不到实例时的中文原因。
	 * 返回值：成功返回 true。
	 */
	bool TryEnable(uint64 StableInstanceId, FString& OutError);

	/**
	 * 按技能定义的同名冲突策略（Reject / Merge / Independent）登记技能或追加合并贡献者（Step 21）。
	 * 参数：
	 *   OwnerSeat - 持有者座位（0 或 1）；
	 *   Source - 来源类别；
	 *   Def - 技能定义（读取 SkillId 与 SameNamePolicy）；
	 *   BoundEntityCardId / BoundStatusId / BoundMainSealId - 分别为装备、状态、主印的真实来源锚点；
	 *   ContributorProbBonusBp - 该贡献者附带的万分比概率增量（用于 Merge 策略移除后重算）；
	 *   OutInstance - 输出注册或合并后的主技能实例；
	 *   OutContributorId - 输出本次分配的贡献者 ID；
	 *   OutError - 拒绝装配或参数非法时的中文原因。
	 * 返回值：登记或合并成功返回 true；策略拒绝返回 false 且原注册表零变更。
	 */
	bool TryRegisterWithPolicy(
		int32 OwnerSeat,
		EHeroKillSkillInstanceSource Source,
		const FHeroKillSkillDefinition& Def,
		int32 BoundEntityCardId,
		const FString& BoundStatusId,
		int32 ContributorProbBonusBp,
		FHeroKillSkillInstance& OutInstance,
		uint64& OutContributorId,
		FString& OutError,
		uint64 BoundMainSealId = 0);

	/**
	 * 从合并技能实例中移除单个贡献者并重算剩余在位状态（Step 21）。
	 * 若移除后仍有其他在位贡献者，主实例继续保持在位并保留已用次数；若全部移除，主实例标记离场。
	 * 参数：StableInstanceId - 主技能实例号；ContributorId - 要移除的贡献者 ID；OutError - 失败原因。
	 * 返回值：移除成功返回 true。
	 */
	bool TryRemoveContributor(uint64 StableInstanceId, uint64 ContributorId, FString& OutError);

	/**
	 * 只读判断指定技能实例在当前实时对局中是否处于“存活、未禁用、来源锚点仍在位”状态（Step 21，供光环汇总与重验共用）。
	 * 参数：Battle - 当前对局；Instance - 待检查的技能实例；IgnoredEquipmentId - 当前结算忽略的装备实体，0 表示全量。
	 * 返回值：有效返回 true，否则返回 false。
	 */
	bool IsInstanceAnchoredAndEnabled(const FHeroKillBattle& Battle, const FHeroKillSkillInstance& Instance, int32 IgnoredEquipmentId = 0) const;

	/**
	 * 只读汇总合并技能实例下所有仍在位且锚点有效贡献者的万分比概率增量（Step 21）。
	 * 参数：Battle - 当前对局；Instance - 目标技能实例。
	 * 返回值：有效贡献者的 ProbBonusBp 之和。
	 */
	int32 GetMergedActiveProbBonusBp(const FHeroKillBattle& Battle, const FHeroKillSkillInstance& Instance) const;

	/** 标记来源已被拆掉。 */
	bool TryDetach(uint64 StableInstanceId, FString& OutError);

	/** 标记持有者阵亡。该座位上的实例出队时都会跳过。 */
	void KillOwner(int32 OwnerSeat);

	/**
	 * 测试夹具专用：按稳定实例号写入本回合/整局已用次数，用于 19B 验证限次边界（真实计次累加归 Step 20）。
	 */
	bool TestOnly_SetUsageCount(uint64 StableInstanceId, int32 InUsedThisTurn, int32 InUsedThisMatch, FString& OutError);

	/**
	 * 离线重验（兼容 Step 19 既有测试）。
	 * 参数：InstanceId - 要检查的实例；OutSkip - 失败时的跳过记录。
	 * 返回值：仍可执行返回 true。
	 */
	bool TryRecheck(uint64 StableInstanceId, FHeroKillSkillSkip& OutSkip) const;

	/**
	 * 实时对局重验（19B）：直接查 Battle 内的技能定义、存活、装备/状态在位、目标规则、颜色手牌费用与零值不限契约。
	 * 参数：StableInstanceId - 实例号；Context - 实时对局与目标上下文；OutSkip - 失败跳过记录。
	 * 返回值：仍可执行返回 true；任何条件不满足返回 false 且不修改对局与随机流。
	 */
	bool TryRecheck(uint64 StableInstanceId, const FHeroKillSkillRecheckContext& Context, FHeroKillSkillSkip& OutSkip) const;

private:
	/** 下一个实例号。从 1 起，不按来源类别跳号。 */
	uint64 NextInstanceId = 1;

	/** 下一个贡献者编号。从 1 起单调递增。 */
	uint64 NextContributorId = 1;

	/** 已登记实例。 */
	TArray<FHeroKillSkillInstance> Instances;

	/** 同一持有者、来源类别和定义只允许一份。 */
	bool ContainsSource(int32 OwnerSeat, EHeroKillSkillInstanceSource Source, const FString& DefId) const;
};

/**
 * 同一时点的触发队列。
 * 职责：按固定顺序排序，并在出队执行前和确认提交前各做一次独立重验。
 * 依赖：注册表的当前状态与可选实时对局上下文。
 * 生命周期边界：值对象。排序与重验不修改注册表或对局。
 */
class HEROKILLCORE_API FHeroKillSkillQueue
{
public:
	/** 放入候选。排序前的放入顺序不影响最终顺序。 */
	void Add(const FHeroKillSkillTrigger& Trigger);

	/**
	 * 按阶段、优先级、座次和稳定键排序（兼容双座位默认调用）。
	 * 参数：ActiveSeat - 当前行动者。座次从他起算。
	 */
	void Sort(int32 ActiveSeat);

	/**
	 * 按阶段、优先级、N 人环形逆时针座次和稳定键排序（Step 28）。
	 * 参数：ActiveSeat - 当前行动者；SeatCount - 本局总座位数（2..7）。
	 */
	void Sort(int32 ActiveSeat, int32 SeatCount);

	/** 排序后的只读序列。 */
	const TArray<FHeroKillSkillTrigger>& GetOrdered() const { return Ordered; }

	/** Step 28B：按持有者自选结果替换已排序队列。 */
	void ReplaceOrdered(const TArray<FHeroKillSkillTrigger>& InOrdered) { Ordered = InOrdered; }

	/** 出队即将执行前重验（离线兼容重载）。 */
	bool TryPrepareExecute(int32 Index, const FHeroKillSkillRegistry& Registry, FHeroKillSkillSkip& OutSkip) const;

	/** 等待玩家确认返回提交前再重验一次（离线兼容重载）。 */
	bool TryPrepareConfirm(int32 Index, const FHeroKillSkillRegistry& Registry, FHeroKillSkillSkip& OutSkip) const;

	/** 出队即将执行前基于实时对局上下文重验（19B）。 */
	bool TryPrepareExecute(int32 Index, const FHeroKillSkillRegistry& Registry, const FHeroKillSkillRecheckContext& Context, FHeroKillSkillSkip& OutSkip) const;

	/** 等待玩家确认返回提交前基于实时对局上下文重验（19B）。 */
	bool TryPrepareConfirm(int32 Index, const FHeroKillSkillRegistry& Registry, const FHeroKillSkillRecheckContext& Context, FHeroKillSkillSkip& OutSkip) const;

private:
	/** 排序后的候选。 */
	TArray<FHeroKillSkillTrigger> Ordered;

	/** 两个检查点共用的离线重验。 */
	bool Recheck(const FHeroKillSkillTrigger& Trigger, const FHeroKillSkillRegistry& Registry, FHeroKillSkillSkip& OutSkip) const;

	/** 两个检查点共用的实时对局重验。 */
	bool RecheckRealtime(const FHeroKillSkillTrigger& Trigger, const FHeroKillSkillRegistry& Registry, const FHeroKillSkillRecheckContext& Context, FHeroKillSkillSkip& OutSkip) const;
};
