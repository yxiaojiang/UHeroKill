// 版权与工程归属：HeroKill
// 职责：声明父子技能连锁调度、四元组去重防同事件重复触发、重入拦截与触发链诊断追踪。
// 依赖：UE Core、HeroKillSkillDefinition.h、HeroKillSkillRegistry.h。
// 生命周期边界：纯静态无状态协调器；连锁栈与去重表由 FHeroKillBattle 持有并在根操作结束后清空。

#pragma once

#include "CoreMinimal.h"
#include "Skills/HeroKillSkillDefinition.h"
#include "Skills/HeroKillSkillRegistry.h"

class FHeroKillBattle;

/**
 * 父子技能连锁、去重与诊断追踪协调器（Step 21）。
 * 职责：
 *   1. 按四元组 (EventId, SourceInstanceId, EffectIdx, JudgeUnit) 生成去重键并拦截同一事件内的重复触发；
 *   2. 按技能 ReentryPolicy 拦截嵌套父子链中的自身重入；
 *   3. 记录当前根操作的技能触发链描述，供 BudgetExceeded 异常熔断导出完整复现链；
 *   4. 压栈保存父技能续体并派发子时点（支持同步收尾与挂起后异步恢复父游标）。
 * 依赖：FHeroKillBattle（友元）、FHeroKillSkillExecutor（友元）。
 * 生命周期边界：无状态静态工具类。
 */
class HEROKILLCORE_API FHeroKillSkillChain
{
public:
	/**
	 * 构造四元组去重键字符串："(EventId,SourceInstanceId,EffectIdx,JudgeUnit)"。
	 */
	static FString MakeDedupKey(
		uint64 EventId,
		uint64 StableInstanceId,
		int32 EffectIndex,
		EHeroKillSkillJudgmentUnit JudgmentUnit);

	/**
	 * 检查当前触发器是否命中同事件四元组去重或禁止重入策略；未命中时返回 true。
	 * 参数：Battle - 当前对局；EventId - 绑定事件号；Trigger - 触发器；Def - 技能定义；OutSkipReason - 命中拦截时的中文原因。
	 * 返回值：允许执行返回 true；应跳过返回 false。
	 */
	static bool CanExecuteWithoutDedupOrReentry(
		const FHeroKillBattle& Battle,
		uint64 EventId,
		const FHeroKillSkillTrigger& Trigger,
		const FHeroKillSkillDefinition& Def,
		FString& OutSkipReason);

	/**
	 * 将已通过检查的触发器四元组记入当前根操作去重表。
	 */
	static void MarkExecutedDedup(
		FHeroKillBattle& Battle,
		uint64 EventId,
		const FHeroKillSkillTrigger& Trigger,
		const FHeroKillSkillDefinition& Def);

	/**
	 * 向当前根操作的触发链追踪日志追加一条可读条目（超预算时随 BudgetDiagnostic 一并导出）。
	 */
	static void AppendTriggerTrace(
		FHeroKillBattle& Battle,
		uint64 EventId,
		const FString& TimingName,
		const FString& DefId,
		int32 OwnerSeat);

	/**
	 * 在父技能效果执行期间派发子时点（支持新建子事件帧，或复用同 EventId 验证四元组去重）。
	 * 参数：
	 *   Battle - 当前对局；
	 *   TimingName - 子时点名称；
	 *   bHasTargetSeat / TargetSeat - 传给子时点的目标上下文；
	 *   bReuseSameEventId - true 时沿用 ParentEventId（用于同事件去重验证）；false 时压入新子事件帧（计入预算）；
	 *   ParentEventId - 父技能当前绑定的事件号；
	 *   bOutChildSuspended - 若子时点挂起等待玩家响应，输出 true，调用方父循环须暂停等待异步恢复；
	 *   OutError - 失败或预算超限时的中文原因。
	 * 返回值：子时点完成或合法挂起返回 true；预算超限或内部失败返回 false。
	 */
	static bool TryTriggerNestedTiming(
		FHeroKillBattle& Battle,
		const FString& TimingName,
		bool bHasTargetSeat,
		int32 TargetSeat,
		bool bReuseSameEventId,
		uint64 ParentEventId,
		bool& bOutChildSuspended,
		FString& OutError);
};
