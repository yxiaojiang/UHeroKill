// 版权与工程归属：HeroKill
// 职责：声明 Step 20 技能费用校验、可执行效果预检、目标/分支规则解析与效果落地执行器。
// 依赖：UE Core、FHeroKillFunnel、FHeroKillSkillDefinition。不创建 UObject。
// 生命周期边界：纯静态无状态工具类；校验函数全程只读，落地函数仅在判定成功后修改受控牌区与体力状态。

#pragma once

#include "CoreMinimal.h"
#include "Probability/HeroKillFunnel.h"
#include "Skills/HeroKillSkillDefinition.h"

class FHeroKillBattle;
struct FHeroKillSkillExecutionRecord;

/**
 * 技能效果与规则校验模块（Step 20 SRP 拆分）。
 * 职责：
 *   1. 只读预检技能效果处理器在当前阶段是否可执行，防止尚未实现的效果误扣费或中断合法结算；
 *   2. 只读校验费用牌张数、去重、手牌归属与可选颜色门槛；
 *   3. 解析技能目标/分支选择参数、筛选存活合法候选目标、复核判定后目标是否仍有效；
 *   4. 在概率判定成功后落地执行已实现效果（摸牌、回血）并写入七级漏斗统计。
 * 依赖：FHeroKillBattle（友元）、FHeroKillZoneEffects（友元）、FHeroKillCardAttributeRules。
 * 生命周期边界：无状态静态入口，不持有对局或续体状态。
 */
class HEROKILLCORE_API FHeroKillSkillEffects
{
public:
	/**
	 * 只读校验处理器、发动方式与效果顺序。转化仅限主动技的唯一效果，子时点只能放在末尾。
	 * 参数：Def - 技能定义；OutError - 空列表、处理器未实现或组合不支持时的中文原因。
	 * 返回值：全部可执行返回 true；否则返回 false 且不消耗任何费用、次数或随机数。
	 */
	static bool ValidateExecutableEffects(const FHeroKillSkillDefinition& Def, FString& OutError);

	/**
	 * 只读校验费用牌列表是否满足技能定义（张数、去重、在持有者手牌区、可选颜色门槛）。
	 * 参数：Battle - 当前对局；OwnerSeat - 持有者座位；Def - 技能定义；CostEntityCardIds - 提交的费用牌；OutError - 失败原因。
	 * 返回值：全部满足返回 true；失败时零变更。
	 */
	static bool ValidateSkillCostCards(
		const FHeroKillBattle& Battle,
		int32 OwnerSeat,
		const FHeroKillSkillDefinition& Def,
		const TArray<int32>& CostEntityCardIds,
		FString& OutError);

	/**
	 * 构造七级漏斗分组键。
	 * 参数：Def - 技能定义；FinalThreshold - 最终万分比阈值。
	 * 返回值：带 SourceId、JudgmentUnit 与 FinalThreshold 的漏斗键。
	 */
	static FHeroKillFunnelKey MakeFunnelKey(const FHeroKillSkillDefinition& Def, int32 FinalThreshold, int32 SkillLevel = 0);

	/**
	 * 从效果参数读取可选分支列表（逗号分隔的 ChoiceBranches 字符串）。
	 * 参数：Def - 技能定义。
	 * 返回值：去重、去空白后的可选分支名称列表。
	 */
	static TArray<FString> ExtractAllowedBranches(const FHeroKillSkillDefinition& Def);

	/**
	 * 判断技能效果是否声明了判定成功后显式选目标（RequireTargetChoice=true）。
	 * 参数：Def - 技能定义。
	 * 返回值：声明延后选目标返回 true，否则返回 false。
	 */
	static bool HasExplicitTargetChoiceParam(const FHeroKillSkillDefinition& Def);

	/**
	 * 按目标规则收集当前场上存活的合法候选座位列表。
	 * 参数：Battle - 当前对局；OwnerSeat - 技能持有者座位；TargetRule - 目标规则（None/Self/Other/Any）。
	 * 返回值：满足规则且存活的座位列表；TargetRule 为 None 时返回空列表。
	 */
	static TArray<int32> CollectAllowedTargetSeats(const FHeroKillBattle& Battle, int32 OwnerSeat, const FString& TargetRule);

	/**
	 * 校验最终作用目标在当前局面是否仍合法且存活。
	 * 参数：Battle - 当前对局；OwnerSeat - 技能持有者座位；TargetRule - 目标规则；TargetSeat - 待作用目标座位。
	 * 返回值：仍合法存活返回 true；TargetRule 为 None 时直接返回 true。
	 */
	static bool IsTargetStillValidForEffect(const FHeroKillBattle& Battle, int32 OwnerSeat, const FString& TargetRule, int32 TargetSeat);

	/**
	 * 写入单条被隔离/跳过的被动技能执行日志与漏斗计数（零扣费、零计次、零抽数）。
	 */
	static void AppendSkippedPassiveRecord(
		FHeroKillBattle& Battle,
		uint64 StableInstanceId,
		const FString& DefId,
		int32 OwnerSeat,
		const FString& ListenTiming,
		const FHeroKillSkillDefinition* Def,
		const FString& Reason);

	/**
	 * 从伤害事件角色上下文独立解析单条技能的效果目标（避免将受伤座位强加给 Self 或延后选目标技能）。
	 */
	static void ResolveDamageSkillEffectTarget(
		const FHeroKillSkillDefinition& Def,
		int32 OwnerSeat,
		const FString& MatchedTiming,
		int32 DamageSourceSeat,
		int32 DamageTargetSeat,
		bool& bOutHasTargetSeat,
		int32& OutTargetSeat);

	/**
	 * 只读判定单条效果处理器是否实际消费指定的整数 NumericParam（运行时写入与绑定诊断共用唯一口径）。
	 * 参数：Battle - 当前对局（用于解析转化虚拟牌定义）；Effect - 单条效果规格；ParamName - 参数名。
	 * 返回值：该效果处理器实际读取此数值参数返回 true，否则返回 false。
	 */
	static bool DoesEffectConsumeNumericParam(const FHeroKillBattle& Battle, const FHeroKillEffectSpec& Effect, const FString& ParamName);

	/**
	 * 只读判定技能定义（含目标规则与各主效果处理器）是否实际消费指定的整数 NumericParam。
	 */
	static bool DoesSkillConsumeNumericParam(const FHeroKillBattle& Battle, const FHeroKillSkillDefinition& Def, const FString& ParamName);

	/** 无对局上下文的静态判定入口：供单将预览与对局绑定共用同一数值参数消费规则。 */
	static bool DoesSkillConsumeNumericParamForCards(
		const TMap<FString, FHeroKillCardDefinition>* CardsById,
		const FHeroKillSkillDefinition& Def,
		const FString& ParamName);

	/**
	 * 嵌套子时点挂起并弹栈恢复后，按原父事件压栈并继续执行延后的辅印追加子效果。
	 * 参数：Battle - 当前对局；OutError - 预算超限或通道异常时的中文原因。
	 * 返回值：全部追加子效果完成返回 true；预算超限或异常返回 false。
	 */
	static bool ResumePendingAppendedEffects(FHeroKillBattle& Battle, FString& OutError);

	/**
	 * 在判定成功后落地执行技能效果列表并写入七级漏斗（若目标已失效则记录 NaturalSuccessTargetLost 且绝不撤销判定与计次）。
	 * 参数：
	 *   Battle - 当前对局；
	 *   Def - 技能定义；
	 *   EventId - 当前技能事件 ID；
	 *   TargetSeat - 效果最终作用目标座位（无目标时为 -1，回退为技能持有者座位）；
	 *   ChosenBranch - 效果分支名（无分支时为空）；
	 *   InOutRecord - 本次执行记录（回写目标、分支与生效标记）；
	 *   OutError - 内部通道执行失败时的中文原因；
	 *   bOutChildSuspended - 可选输出：若效果派发了嵌套子时点且子时点挂起等待玩家响应，置为 true。
	 * 返回值：效果结算完成或合法目标失效记录完成返回 true；底层移牌/回血通道异常或预算超限返回 false。
	 */
	static bool ApplyEffectsAndFinishRecord(
		FHeroKillBattle& Battle,
		const FHeroKillSkillDefinition& Def,
		uint64 EventId,
		int32 TargetSeat,
		const FString& ChosenBranch,
		FHeroKillSkillExecutionRecord& InOutRecord,
		FString& OutError,
		bool* bOutChildSuspended = nullptr);

private:
	/** 执行单条已校验的效果规格（内部共用，支持主效果与辅印追加子效果）。 */
	static bool ExecuteSingleEffect(
		FHeroKillBattle& Battle,
		const FHeroKillEffectSpec& Effect,
		uint64 CurrentEventId,
		int32 EffectSeat,
		const FString& ChosenBranch,
		FHeroKillSkillExecutionRecord& InOutRecord,
		FString& OutError,
		bool& bOutSuspendedByChild);

	/** 依次为辅印追加子效果压入父子事件、扣减操作级预算并校验实际栈顶父事件一致。 */
	static bool ExecuteAppendedSealEffects(
		FHeroKillBattle& Battle,
		const TArray<FHeroKillSealAppendedRuntimeEffect>& AppendedList,
		uint64 ParentEventId,
		int32 EffectSeat,
		const FString& ChosenBranch,
		FHeroKillSkillExecutionRecord& InOutRecord,
		FString& OutError);
};
